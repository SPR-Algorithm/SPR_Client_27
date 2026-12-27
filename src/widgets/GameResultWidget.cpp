#include "GameResultWidget.h"
#include "../ui/PopupOverlayPolicy.h"
#include <QCoreApplication>
#include <QDir>
#include <QPainterPath>
#include <QRegularExpression>
#include <QShortcut>
#include <algorithm>

namespace {
const QColor red("#fa9083"), blue("#85c6f2"), text("#eff6fb"), muted("#acc2d0");
const QColor line("#405767");
constexpr auto left = Qt::AlignLeft | Qt::AlignVCenter;
constexpr auto right = Qt::AlignRight | Qt::AlignVCenter;
constexpr auto center = Qt::AlignCenter;

QColor tint(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}

qreal phase(qreal value, qreal delay, qreal length)
{
    const qreal t = 1 - qBound(0., (value - delay) / length, 1.);
    return 1 - t * t * t;
}

void label(QPainter &p, QRectF box, const QString &str, int size, QColor ink,
           Qt::Alignment alignment = center, bool bold = false, bool numeric = false)
{
    QFont font(numeric ? "Bahnschrift" : "Microsoft YaHei UI");
    font.setWeight(bold ? QFont::Bold : QFont::Normal);
    font.setPixelSize(size);
    p.setFont(font);
    p.setPen(ink);
    p.drawText(box, alignment | Qt::TextSingleLine,
               p.fontMetrics().elidedText(str, Qt::ElideRight, int(box.width())));
}

QString valueText(int n)
{
    return n < 0 ? QStringLiteral("—") : QLocale(QLocale::English).toString(n);
}

constexpr qreal scoreRailY = 202;
const QColor gold("#f2cf8e");

// 延续指挥屏 16° 阵营分界。读数区只保留底色，避免分界线穿过文字。
void reportSurface(QPainter &p)
{
    QLinearGradient teams(-60,211,1260,589);
    teams.setColorAt(0, QColor("#432e36"));
    teams.setColorAt(.21, QColor("#52363c"));
    teams.setColorAt(.493, QColor("#30252d"));
    teams.setColorAt(.494, QColor("#68555c"));
    teams.setColorAt(.496, QColor("#0c131a"));
    teams.setColorAt(.504, QColor("#0c131a"));
    teams.setColorAt(.506, QColor("#526573"));
    teams.setColorAt(.507, QColor("#243443"));
    teams.setColorAt(.79, QColor("#31485e"));
    teams.setColorAt(1, QColor("#233849"));
    p.fillRect(0,0,1200,800,teams);
    p.fillRect(0,0,1200,50,QColor(15,27,37,217));
    p.fillRect(0,50,1200,1,tint(muted,80));

    QLinearGradient table(0,0,1200,0);
    table.setColorAt(0,QColor("#272430"));
    table.setColorAt(.38,QColor("#18242f"));
    table.setColorAt(.62,QColor("#18242f"));
    table.setColorAt(1,QColor("#1a3041"));
    p.fillRect(0,220,1200,580,table);
}

// 抽取赛场边线、基地六边形和高地轮廓，沿队名底板两侧铺开。
void fieldMarkings(QPainter &p, QColor side)
{
    p.save();
    p.setClipRect(QRectF(0,51,493,151),Qt::IntersectClip);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(tint(side,42),1.2,Qt::SolidLine,Qt::FlatCap,Qt::MiterJoin));
    p.drawPolyline(QPolygonF{{0,68},{295,68},{343,16},{450,16}});
    p.drawPolyline(QPolygonF{{0,184},{106,184},{140,212},{327,212},{405,105},{455,105}});
    p.drawPolyline(QPolygonF{{327,224},{414,105},{414,79},{464,26}});
    p.translate(68,126);
    p.drawPolygon(QPolygonF{{0,-76},{67,-38},{67,38},{0,76},{-67,38},{-67,-38}});
    p.setPen(QPen(tint(side,27),5));
    p.drawLine(-74,-12,-36,-12);
    p.drawLine(-74,0,-36,0);
    p.drawLine(-74,12,-36,12);
    p.restore();
}

// 玻璃只有一个宽反射面。扫光不参与长度和边界的计算。
void sheen(QPainter &p, const QRectF &r, qreal progress, int strength)
{
    if (progress <= 0 || progress >= 1) return;
    const qreal x = r.left() - 130 + (r.width()+260)*progress;
    QLinearGradient light(x-91,r.top(),x+91,r.top()+65);
    light.setColorAt(0,QColor(241,251,255,0));
    light.setColorAt(.42,QColor(241,251,255,strength));
    light.setColorAt(.48,QColor(241,251,255,strength/2));
    light.setColorAt(1,QColor(241,251,255,0));
    p.fillRect(r,light);
}

void scoreRail(QPainter &p, int redPoints, int bluePoints, qreal fill, qreal sweep)
{
    constexpr qreal w = 1160, h = 18;
    const qreal total = qreal(redPoints)+bluePoints;
    const qreal split = total > 0 ? w*redPoints/total : w/2;
    p.save();
    p.translate(20,scoreRailY);
    p.fillRect(QRectF(0,0,w,h),QColor("#101c26"));
    for (bool cool : {false,true}) {
        const qreal span = cool ? w-split : split;
        if (span <= 0) continue;
        p.save();
        if (cool) { p.translate(w,0); p.scale(-1,1); }
        const qreal x = span*fill;
        const qreal slope = qMin(6.,qMin(x,w-x))*(cool ? -1 : 1);
        const qreal gap = qMin(2.,qMin(x,w-x));
        QPainterPath clip;
        clip.addPolygon(QPolygonF{{0,0},{x+slope-gap,0},{x-slope-gap,h},{0,h}});
        clip.closeSubpath();
        p.setClipPath(clip,Qt::IntersectClip);
        QLinearGradient paint(0,0,0,h);
        paint.setColorAt(0,cool ? QColor("#a9dcf8") : QColor("#ffad9e"));
        paint.setColorAt(.23,cool ? QColor("#72b6e7") : QColor("#ec8272"));
        paint.setColorAt(1,cool ? QColor("#4279a1") : QColor("#a14a44"));
        const QRectF rail(0,0,span+6,h);
        p.fillRect(rail,paint);
        sheen(p,rail,sweep,72);
        p.restore();
    }
    p.restore();
}

enum class Symbol { Control, Damage, Base, Tower, Health, Kills, Rune };

bool headline(Symbol kind) { return kind == Symbol::Control || kind == Symbol::Damage; }
bool countable(Symbol kind) { return kind == Symbol::Rune || kind == Symbol::Kills; }

// 底板沿用车辆卡片的外侧实线、斜切血条和消光玻璃。两侧使用同一量程。
void comparison(QPainter &p, bool cool, bool primary, qreal ratio, qreal sweep)
{
    const auto hue = cool ? blue : red;
    const qreal w = primary ? 474 : 255;
    const qreal h = primary ? 62 : 19;
    const qreal cut = primary ? 24 : 12;
    const QRectF rect(0,0,w,h);
    p.save();
    if (cool) { p.translate(1200,0); p.scale(-1,1); }
    p.translate(494-w,-h/2);
    QPainterPath shape;
    shape.addPolygon(QPolygonF{{0,0},{w,0},{w-cut,h},{0,h}});
    shape.closeSubpath();
    p.setClipPath(shape,Qt::IntersectClip);
    p.fillRect(rect,primary ? QColor(8,19,30,119) : QColor(135,164,185,37));
    if (ratio > 0) {
        const qreal tip = (w-cut/2)*ratio;
        const qreal bevel = qMin(cut/2,tip);
        QPainterPath face;
        face.addPolygon(QPolygonF{{0,0},{tip+bevel,0},{tip-bevel,h},{0,h}});
        face.closeSubpath();
        p.save();
        p.setClipPath(face,Qt::IntersectClip);
        QLinearGradient coat(0,0,w,h*.6);
        if (primary) {
            coat.setColorAt(0,cool ? QColor("#23455c") : QColor("#59333a"));
            coat.setColorAt(.7,cool ? QColor("#375e79") : QColor("#834b4c"));
            coat.setColorAt(1,cool ? QColor("#487d9e") : QColor("#ad5c52"));
        } else {
            coat.setColorAt(0,cool ? QColor("#44799f") : QColor("#ad544e"));
            coat.setColorAt(1,cool ? QColor("#7dbce3") : QColor("#f18f7c"));
        }
        p.fillRect(rect,coat);
        // 光泽沿上沿收窄，数值所在的中段不叠高光。
        QLinearGradient glaze(0,0,0,h);
        glaze.setColorAt(0,QColor(234,247,255,primary ? 66 : 47));
        glaze.setColorAt(.13,QColor(234,247,255,primary ? 15 : 22));
        glaze.setColorAt(.56,QColor(234,247,255,0));
        glaze.setColorAt(1,QColor(6,18,28,primary ? 47 : 52));
        p.fillRect(rect,glaze);
        if (primary) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(238,249,255,16));
            p.drawPolygon(QPolygonF{{0,0},{w*.72,0},{w*.72-cut,h},{0,h}});
            p.setBrush(QColor(237,250,255,12));
            p.drawPolygon(QPolygonF{{0,0},{w,0},{w,h*.15},{w*.34,h*.26},{0,h*.33}});
            sheen(p,rect,sweep,56);
        }
        QLinearGradient rim(0,0,w,0);
        rim.setColorAt(0,tint(hue,123));
        rim.setColorAt(.62,QColor(255,253,243,197));
        rim.setColorAt(1,tint(hue,121));
        p.fillRect(QRectF(0,0,w,1),rim);
        p.setPen(QPen(tint(hue.lighter(130),176),1.5));
        p.drawLine(QPointF(tip+bevel-1,0),QPointF(tip-bevel-1,h));
        p.restore();
    }
    if (primary) {
        p.fillRect(QRectF(0,0,4,h),hue);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(tint(hue,91),1));
        p.drawPath(shape);
    } else {
        for (int i=1;i<4;++i) {
            const qreal x = (w-cut/2)*i/4;
            p.fillRect(QRectF(x,h-5,1,5),QColor(14,27,35,128));
        }
    }
    p.restore();
}

// 亮臂按数量点亮五段；击毁刻度每五次一组，左右同时扩展。
void tally(QPainter &p, Symbol kind, bool cool, int n, int other, qreal reveal)
{
    if (n < 0) return;
    const bool rune = kind == Symbol::Rune;
    const int high = qMax(n,other);
    if ((rune && high > 5) || high > 50) return; // 超出格数时保留完整数字
    const int marks = rune ? 5 : qMax(15, ((high+4)/5)*5);
    const qreal stride = 255./(marks+(marks-1)/5);
    const qreal height = rune ? 14 : 16;
    const qreal edge = rune ? 6 : 0;
    const qreal width = rune ? stride-6 : stride*.52;
    const auto hue = cool ? blue : red;
    p.save();
    if (cool) { p.translate(1200,0); p.scale(-1,1); }
    p.translate(239,-height/2);
    p.setPen(Qt::NoPen);
    for (int i=0;i<marks;++i) {
        const qreal x = stride*(i+i/5);
        const bool lit = i < qRound(n*reveal);
        p.setBrush(lit ? hue : tint(muted,rune ? 40 : 51));
        if (rune) {
            p.drawPolygon(QPolygonF{{x+edge,0},{x+edge+width,0},{x+width,height},{x,height}});
        } else {
            const qreal pad = lit ? 0 : 3;
            p.drawRect(QRectF(x,pad,width,height-2*pad));
        }
    }
    p.restore();
}

void insignia(QPainter &p, Symbol kind, QPointF c, QColor color)
{
    p.save();
    p.translate(c);
    p.setPen(QPen(color,1.75,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    switch (kind) {
    case Symbol::Control:
        p.drawEllipse(QPointF(),7.5,7.5);
        for (int i=0;i<4;++i) {
            p.drawLine(0,-10,0,-6);
            p.rotate(90);
        }
        p.setBrush(color); p.drawEllipse(QPointF(),2.3,2.3);
        break;
    case Symbol::Damage:
        p.setPen(Qt::NoPen); p.setBrush(color);
        p.drawPolygon(QPolygonF{{2,-10},{-8,2},{-1,2},{-4,11},{8,-2},{1,-2},{6,-10}});
        break;
    case Symbol::Base:
        p.drawPolygon(QPolygonF{{0,-10},{9,-5},{9,5},{0,10},{-9,5},{-9,-5}});
        p.drawPolygon(QPolygonF{{0,-5},{4,-2},{4,2},{0,5},{-4,2},{-4,-2}});
        break;
    case Symbol::Tower:
        p.drawPolygon(QPolygonF{{0,-10},{6,-2},{0,5},{-6,-2}});
        p.drawPolyline(QPolygonF{{-9,-1},{0,10},{9,-1}});
        p.drawLine(0,-4,0,0);
        break;
    case Symbol::Health:
        p.drawPolyline(QPolygonF{{-10,0},{-5,0},{-2,-8},{2,8},{5,0},{10,0}});
        break;
    case Symbol::Kills:
        for (int i : {-1,1}) {
            p.save(); p.scale(i,1);
            p.drawLine(-8,9,8,-8); p.drawLine(-9,3,-3,9);
            p.drawPolyline(QPolygonF{{4,-8},{8,-8},{8,-4}});
            p.restore();
        }
        break;
    case Symbol::Rune:
        p.drawEllipse(QPointF(),2,2);
        for (int i=0;i<5;++i) {
            p.drawPolygon(QPolygonF{{-1,-5},{-3,-9},{3,-9},{1,-5}});
            p.rotate(72);
        }
        break;
    }
    p.restore();
}
} // namespace

GameResultWidget::GameResultWidget(QWidget *parent)
    : QWidget(parent)
    , m_frameTimer(new QTimer(this))
    , m_currentFrameIndex(0)
    , m_showStats(true)
    , m_result(Draw)
    , m_reason(TimeUp)
    , m_redScore(0)
    , m_blueScore(0)
    , m_round(1)
    , m_gameTime("00:00")
    , m_victorySound(new QSoundEffect(this))
    , m_redBaseHP(-1)
    , m_blueBaseHP(-1)
    , m_redOutpostHP(-1)
    , m_blueOutpostHP(-1)
    , m_redSentryHP(-1)
    , m_blueSentryHP(-1)
    , m_redEnergyActivations(-1)
    , m_blueEnergyActivations(-1)
{
    setupUI();
    m_reflectionDelay.setSingleShot(true);
    m_reflectionDelay.setInterval(5200);
    connect(&m_reveal, &QVariantAnimation::finished, this, [this] {
        if (isVisible() && m_showStats) m_reflectionDelay.start();
    });
    connect(&m_reflectionDelay, &QTimer::timeout, this, [this] {
        if (!isVisible() || !m_showStats) return;
        m_reveal.setDuration(2050);
        m_reveal.setStartValue(1.);
        m_reveal.setEndValue(2.);
        m_reveal.start();
    });
    connect(&m_reveal, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_progress = v.toReal();
        update();
    });

    // 结算语音属于可选资源，优先读取 Qt 资源，再回退到应用目录附近。
    QString wavPath = ":/sounds/game_finish.mp3";

    if (!QFileInfo::exists(wavPath)) {
        wavPath = QCoreApplication::applicationDirPath() + "/resources/sounds/game_finish.mp3";
    }
    if (!QFileInfo::exists(wavPath)) {
        wavPath = QCoreApplication::applicationDirPath() + "/../../resources/sounds/game_finish.mp3";
    }

    if (QFileInfo::exists(wavPath) && QFileInfo(wavPath).size() > 1024) {
        if (wavPath.startsWith(":")) {
            m_victorySound->setSource(QUrl("qrc" + wavPath));
        } else {
            m_victorySound->setSource(QUrl::fromLocalFile(wavPath));
        }
        m_victorySound->setVolume(0.5);
    } else {
        qWarning() << "Game finish sound (WAV) not found at:" << wavPath;
    }

    connect(m_frameTimer, &QTimer::timeout, this, [this] {
        if (++m_currentFrameIndex >= m_victoryFramePaths.size()) {
            m_frameTimer->stop();
            m_currentFramePixmap = {};
            m_showStats = true;
            startReveal();
        } else {
            m_currentFramePixmap.load(m_victoryFramePaths[m_currentFrameIndex]);
        }
        update();
    });
}

void GameResultWidget::setupUI()
{
    setAttribute(Qt::WA_TranslucentBackground);
    resize(designSize());
    setFocusPolicy(Qt::StrongFocus);
    if (parentWidget()) {
        m_scrim = new QWidget(parentWidget());
        m_scrim->setObjectName("resultBackdrop");
        m_scrim->setStyleSheet("#resultBackdrop {background: rgba(4, 12, 19, 181);}");
        m_scrim->hide();
        connect(this, &QObject::destroyed, m_scrim, &QObject::deleteLater);
    }
    m_closeButton = new QPushButton(QStringLiteral("关闭   Esc"), this);
    m_closeButton->setObjectName(QStringLiteral("dismissResultButton"));
    m_closeButton->setCursor(Qt::PointingHandCursor);
    m_closeButton->setStyleSheet(QStringLiteral(
        "QPushButton {color: #dceaf2;background:rgba(20,36,49,160);border:1px solid #4b606f;}"
        "QPushButton:hover, QPushButton:focus {background:#314b5a;border-color:#9ccde5;}"
        "QPushButton:pressed {background:#12202b;}"));
    connect(m_closeButton, &QPushButton::clicked, this, &GameResultWidget::dismissResult);
    auto *dismissShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    dismissShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(dismissShortcut, &QShortcut::activated, this, &GameResultWidget::dismissResult);
}

void GameResultWidget::dismissResult()
{
    if (!isVisible()) return;
    hide();
    emit closeRequested();
}

void GameResultWidget::hideEvent(QHideEvent *event)
{
    m_frameTimer->stop();
    m_reflectionDelay.stop();
    m_reveal.stop();
    m_progress = 1;
    if (m_scrim) m_scrim->hide();
    m_victorySound->stop();
    QWidget::hideEvent(event);
}

void GameResultWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    const qreal scale = width() / qreal(designSize().width());
    const int w = qMax(62, qRound(92*scale)), h = qMax(18, qRound(32*scale));
    m_closeButton->setGeometry(width() - w - qRound(20*scale),
                               qMax(1, qRound(26*scale) - h/2), w, h);
    QFont font("Microsoft YaHei UI");
    font.setPixelSize(qMax(10, qRound(16*scale)));
    m_closeButton->setFont(font);
}

void GameResultWidget::setResolutionViewport(const QSize &viewport)
{
    m_resolutionViewport = viewport.isEmpty() ? QSize(1920, 1080) : viewport;
    resizeToScaledContent();
    if (m_scrim) m_scrim->setGeometry(parentWidget()->rect());
}

QSize GameResultWidget::scaledContentSize() const
{
    return RM::PopupOverlayPolicy::scaledSize(designSize(), m_resolutionViewport);
}

void GameResultWidget::resizeToScaledContent()
{
    resize(scaledContentSize());
}

void GameResultWidget::startReveal()
{
    m_reflectionDelay.stop();
    m_reveal.stop();
    m_reveal.setDuration(1120);
    m_reveal.setStartValue(0.);
    m_reveal.setEndValue(1.);
    m_progress = 0;
    m_reveal.start();
}

void GameResultWidget::showResult(GameResult result, WinReason reason)
{
    const bool replay = !isVisible() || result != m_result;
    m_result = result;
    m_reason = reason;
    if (!replay) {
        update();
        return;
    }
    m_frameTimer->stop();
    m_reflectionDelay.stop();
    m_reveal.stop();
    m_currentFrameIndex = 0;
    m_currentFramePixmap = {};
    m_victoryFramePaths.clear();
    // 旧赛季保留片头，2027 的裁判结果直接驱动战报入场。
    if (!m_detail.value("modern").toBool()) loadVictoryFrames(result);
    m_showStats = m_currentFramePixmap.isNull();
    resizeToScaledContent();
    if (parentWidget())
        move((parentWidget()->width() - width()) / 2, (parentWidget()->height() - height()) / 2);
    show();
    raise();
    if (m_showStats) startReveal();
    else m_frameTimer->start(10);
    if (m_playVictoryOnShow && m_victorySound->source().isValid()) m_victorySound->play();
    setFocus();
}

void GameResultWidget::setGameData(int redScore, int blueScore, int round, const QString& gameTime)
{
    m_redScore = redScore;
    m_blueScore = blueScore;
    m_round = round;
    m_gameTime = gameTime;
    update();
}

void GameResultWidget::setTeamData(const QString& redTeam, const QString& blueTeam,
                                   const QString& redSchool, const QString& blueSchool)
{
    m_redTeam = redTeam;
    m_blueTeam = blueTeam;
    m_redSchool = redSchool;
    m_blueSchool = blueSchool;
    update();
}

void GameResultWidget::setDetailedStats(const QMap<QString, QVariant>& stats)
{
    m_detail = stats;
    update();
}

void GameResultWidget::setSoundVolume(qreal volume)
{
    if (!m_victorySound) {
        return;
    }
    const qreal clamped = qBound<qreal>(0.0, volume, 1.0);
    m_victorySound->setVolume(clamped);
}

void GameResultWidget::setRobotStats(const QMap<int, RobotStats>& redRobots, const QMap<int, RobotStats>& blueRobots)
{
    m_redRobots = redRobots;
    m_blueRobots = blueRobots;
    update();
}

void GameResultWidget::setEnhancedGameStats(int redBaseHP, int blueBaseHP, int redOutpostHP, int blueOutpostHP,
                                           int redSentryHP, int blueSentryHP, int redEnergyActivations,
                                           int blueEnergyActivations, const QString& mvpPlayer)
{
    m_redBaseHP = redBaseHP;
    m_blueBaseHP = blueBaseHP;
    m_redOutpostHP = redOutpostHP;
    m_blueOutpostHP = blueOutpostHP;
    m_redSentryHP = redSentryHP;
    m_blueSentryHP = blueSentryHP;
    m_redEnergyActivations = redEnergyActivations;
    m_blueEnergyActivations = blueEnergyActivations;
    m_mvpPlayer = mvpPlayer;
    update();
}

void GameResultWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_scrim) {
        m_scrim->setGeometry(parentWidget()->rect());
        m_scrim->show();
        m_scrim->raise();
        raise();
    }
    setFocus();
}

void GameResultWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        dismissResult();
        event->accept();
        return;
    }
    // Ctrl+R 用于现场快速切换结算音效。
    if (event->modifiers() & Qt::ControlModifier && event->key() == Qt::Key_R) {
        if (m_victorySound->isPlaying()) {
            m_victorySound->stop();
        } else {
            m_victorySound->play();
        }
        event->accept();
        return;
    }

    QWidget::keyPressEvent(event);
}

void GameResultWidget::loadVictoryFrames(GameResult result)
{
    qDebug() << "GameResultWidget::loadVictoryFrames called, result =" << static_cast<int>(result);
    m_victoryFramePaths.clear();
    m_currentFrameIndex = 0;
    m_currentFramePixmap = QPixmap();

    QString subdir;
    if (result == BlueWin) {
        subdir = "blue_win_zh";
    } else if (result == RedWin) {
        subdir = "red_win_zh";
    } else if (result == Terminated) {
        // 异常结束使用单独的中文动画目录。
        subdir = "abnormal_termination_zh";
    } else {
        qDebug() << "GameResultWidget::loadVictoryFrames early return, no animation for this result";
        return;
    }

    QString appDir = QCoreApplication::applicationDirPath();
    QDir dir;

    QStringList candidateDirs;
    // 打包版本优先读取 qrc，开发环境再尝试可执行文件和源码目录附近的资源。
    candidateDirs << (QString(":/images/resultpanel/") + subdir);
    candidateDirs << appDir + "/resources/images/resultpanel/" + subdir;
    candidateDirs << appDir + "/../resources/images/resultpanel/" + subdir;
    candidateDirs << appDir + "/../../resources/images/resultpanel/" + subdir;
    candidateDirs << appDir + "/../../../resources/images/resultpanel/" + subdir;
    // IDE 从项目目录启动时使用工作目录兜底。
    candidateDirs << QDir::currentPath() + "/resources/images/resultpanel/" + subdir;

    for (const QString& candidate : candidateDirs) {
        dir.setPath(candidate);
        bool exists = dir.exists();
        // QDir::exists 同时支持文件系统目录和 qrc 路径。
        if (exists) {
            break;
        }
    }

    if (!dir.exists()) {
        return;
    }

    QStringList filters;
    filters << "*.png";
    dir.setNameFilters(filters);
    QFileInfoList fileList = dir.entryInfoList(QDir::Files);

    if (fileList.isEmpty()) {
        return;
    }

    // 按文件名中的帧序号排序，避免 10.png 排在 2.png 前面。
    std::sort(fileList.begin(), fileList.end(), [](const QFileInfo &a, const QFileInfo &b) {
        // 兼容 blue_win_123.png 一类命名。
        QString nameA = a.fileName();
        QString nameB = b.fileName();

        static QRegularExpression re("(\\d+)");
        QRegularExpressionMatch matchA = re.match(nameA);
        QRegularExpressionMatch matchB = re.match(nameB);

        int numA = matchA.hasMatch() ? matchA.captured(1).toInt() : 0;
        int numB = matchB.hasMatch() ? matchB.captured(1).toInt() : 0;

        return numA < numB;
    });

    for (const QFileInfo& fileInfo : fileList) {
        m_victoryFramePaths.append(fileInfo.absoluteFilePath());
    }
    // 预加载首帧，首次绘制时不再等待磁盘读取。
    if (!m_victoryFramePaths.isEmpty()) {
        m_currentFramePixmap.load(m_victoryFramePaths.first());
    }
}


QPixmap GameResultWidget::portrait(const QString &path)
{
    if (!m_iconCache.contains(path))
        m_iconCache.insert(path, QPixmap(path));
    return m_iconCache.value(path);
}

void GameResultWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing |
                     QPainter::SmoothPixmapTransform);
    p.scale(width() / qreal(designSize().width()), height() / qreal(designSize().height()));
    if (!m_showStats && !m_currentFramePixmap.isNull()) {
        const auto size = m_currentFramePixmap.size().scaled(designSize(), Qt::KeepAspectRatio);
        p.drawPixmap((1200-size.width())/2, (800-size.height())/2,
                     size.width(), size.height(), m_currentFramePixmap);
        return;
    }

    p.setClipRect(QRectF(0,0,1200,800));
    reportSurface(p);
    drawHeader(p);
    drawStatsComparison(p);
    p.fillRect(32,757,1136,1,tint(line,155));
    label(p,{35,757,550,40},m_detail.value("modern").toBool()
           ? QStringLiteral("击毁数按本局已接收的事件统计") : QStringLiteral("本局战报"),
           15,muted,left);
    label(p,{494,757,671,40},"+ 领先差值　　　　— 未上报或不适用",15,muted,right);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(156,193,214,105),1));
    p.drawRect(QRectF(.5,.5,1199,799));
}

void GameResultWidget::drawHeader(QPainter &p)
{
    const bool won = m_result == RedWin || m_result == BlueWin;
    const QColor accent = !won ? text : m_result == RedWin ? red : blue;
    const QString verdict = m_result == Terminated ? QStringLiteral("比赛终止") :
                            m_result == Draw ? QStringLiteral("平局") :
                            m_result == RedWin ? QStringLiteral("红方获胜") : QStringLiteral("蓝方获胜");
    const qreal entry = phase(m_progress,0,.55);
    const qreal fill = phase(m_progress,.04,.60);
    const qreal sweep = m_progress > 1 ? m_progress-1 : (m_progress-.21)/.74;

    p.save();
    // 与指挥屏战场事件共用的纸页图形。
    p.setPen(QPen(muted,1.6));
    p.setBrush(Qt::NoBrush);
    p.drawRect(QRectF(25,15,16,20));
    for (int i=0;i<3;++i) p.drawLine(29,20+5*i,i==2 ? 34 : 37,20+5*i);
    label(p,{53,0,106,50},"本局战报",20,text,left,true);
    p.fillRect(151,16,1,18,tint(muted,126));
    const auto mode = m_detail.value("mode").toString();
    const auto round = QStringLiteral("第 %1 局").arg(m_round);
    label(p,{170,0,612,50},mode.isEmpty() ? round : mode+"   ·   "+round,17,muted,left);
    label(p,{904,0,76,50},"用时",16,muted,right);
    label(p,{992,1,86,50},m_gameTime,21,text,left,true,true);

    for (bool b : {false,true}) {
        const auto side = b ? blue : red;
        const auto alignment = b ? right : left;
        const auto team = b ? m_blueTeam : m_redTeam;
        const auto school = b ? m_blueSchool : m_redSchool;
        const auto title = school.isEmpty() || team.startsWith(school) ? team : school+" "+team;
        const bool ours = m_detail.contains("ownBlue") && m_detail.value("ownBlue").toBool() == b;
        p.save();
        p.setOpacity(entry);
        p.translate((b ? 1 : -1)*46*(1-entry),0);
        p.save();
        if (b) { p.translate(1200,0); p.scale(-1,1); }
        fieldMarkings(p,side);
        p.restore();
        p.drawPixmap(b ? 1100 : 36,94,64,64,portrait(b ? ":/images/top_mid/blue_team_logo.png"
                                                      : ":/images/top_mid/red_team_logo.png"));
        const auto name = title.isEmpty() ? QStringLiteral("队名未上报") : title;
        const qreal x = b ? 755 : 116;
        label(p,{x,88,329,28},(b ? QStringLiteral("蓝方") : QStringLiteral("红方")) +
              (ours ? QStringLiteral("  ·  我方") : QString()),18,side,alignment,true);
        label(p,{x,118,329,48},name,name.size()>16 ? 21 : 26,text,alignment,true);
        p.restore();
    }

    // 总比分和本局判定分行显示，单局胜负不由总比分推算。
    const QPolygonF plate{{469,51},{731,51},{765,174},{734,202},
                          {466,202},{435,174}};
    QLinearGradient face(0,51,0,202);
    face.setColorAt(0,QColor("#26343d"));
    face.setColorAt(.65,QColor("#15232c"));
    face.setColorAt(1,QColor("#14212b"));
    p.setPen(Qt::NoPen);
    p.setBrush(face);
    p.drawPolygon(plate);
    p.setOpacity(fill);
    label(p,{500,56,200,30},"总比分",16,muted,center);
    p.save();
    p.translate(0,7*(1-fill));
    for (bool b : {false,true}) {
        const auto n = QString::number(b ? m_blueScore : m_redScore);
        label(p,{b ? 615. : 497.,78,88,82},n,n.size() > 1 ? 62 : 80,
              b ? blue : red,center,true,true);
    }
    p.fillRect(597,107,6,6,muted);
    p.fillRect(597,125,6,6,muted);
    p.restore();
    QString reason = m_settlementReason;
    if (reason.isEmpty()) {
        switch (m_reason) {
        case BaseDestroyed: reason = QStringLiteral("基地被摧毁"); break;
        case Surrender: reason = QStringLiteral("对方认输"); break;
        case RefereeTerminated: reason = QStringLiteral("裁判终止"); break;
        case TimeUp: break;
        }
    }
    if (reason == "平局" || reason.isEmpty())
        reason = m_result == Draw ? QStringLiteral("双方战平") : QStringLiteral("本局结束");
    else if (reason == "控制度") reason = QStringLiteral("控制度判定");
    else if (reason == "全队总攻击伤害") reason = QStringLiteral("累计伤害判定");
    else if (reason == "全队机器人总剩余血量") reason = QStringLiteral("剩余血量判定");
    else if (reason == "主裁判手动判定胜负") reason = QStringLiteral("主裁判判定");
    p.setOpacity(phase(m_progress,.15,.32));
    if (won && !reason.isEmpty()) {
        label(p,{461,156,132,37},verdict,21,accent,right,true);
        p.fillRect(606,167,1,16,tint(muted,112));
        label(p,{619,156,129,37},reason,17,QColor("#d0dde5"),left);
    } else {
        label(p,{469,156,262,37},verdict,21,text,center,true);
    }
    p.restore();
    scoreRail(p,m_redScore,m_blueScore,fill,sweep);
}

void GameResultWidget::drawStatsComparison(QPainter &p)
{
    struct Metric { Symbol icon; QString title; int red; int blue; bool decisive = false; };
    QList<Metric> metrics;
    const bool modern = m_detail.value("modern").toBool();
    const bool bases = m_detail.value("bases", true).toBool();
    auto pair = [&](Symbol icon, const QString &name, const QString &field, const QString &reason) {
        metrics.append({icon,name,m_detail.value("red" + field,-1).toInt(),
                        m_detail.value("blue" + field,-1).toInt(),m_settlementReason == reason});
    };
    auto totals = [](const auto &robots, int RobotStats::*field) {
        int n = 0;
        for (const auto &r : robots) n += qMax(0,r.*field);
        return robots.isEmpty() ? -1 : n;
    };
    if (m_detail.value("control").toBool())
        pair(Symbol::Control,"控制度","Control","控制度");
    if (modern) {
        pair(Symbol::Damage,"累计伤害","Damage","全队总攻击伤害");
    } else {
        metrics.append({Symbol::Damage,"累计伤害",
            m_detail.value("redTotalDamage",totals(m_redRobots,&RobotStats::damageDealt)).toInt(),
            m_detail.value("blueTotalDamage",totals(m_blueRobots,&RobotStats::damageDealt)).toInt()});
    }
    if (bases) {
        metrics.append({Symbol::Base,"基地血量",m_redBaseHP,m_blueBaseHP,m_settlementReason == "基地被摧毁"});
        metrics.append({Symbol::Tower,"前哨站血量",m_redOutpostHP,m_blueOutpostHP});
    }
    if (modern) {
        pair(Symbol::Health,"全队剩余血量","Health","全队机器人总剩余血量");
        metrics.append({Symbol::Kills,"击毁数",m_detail.value("redKills",-1).toInt(),
                        m_detail.value("blueKills",-1).toInt()});
    } else {
        metrics.append({Symbol::Health,"全队剩余血量",totals(m_redRobots,&RobotStats::currentHP),
                        totals(m_blueRobots,&RobotStats::currentHP)});
        metrics.append({Symbol::Kills,"击毁数",totals(m_redRobots,&RobotStats::kills),
                        totals(m_blueRobots,&RobotStats::kills)});
    }
    if (bases) metrics.append({Symbol::Rune,"机关亮臂数",m_redEnergyActivations,m_blueEnergyActivations});

    // 战果、存量、计数三个层级。赛制不含的项目不占位。
    auto units = [](Symbol kind) { return headline(kind) ? 84 : countable(kind) ? 58 : 68; };
    int total = 0;
    for (const auto &m : metrics) total += units(m.icon);
    const qreal scale = 488./total;
    qreal y = 242;
    int index = 0;
    for (const auto &m : metrics) {
        const bool primary = headline(m.icon);
        const bool count = countable(m.icon);
        const qreal step = units(m.icon)*scale;
        if (index && (primary != headline(metrics[index-1].icon) ||
                      count != countable(metrics[index-1].icon))) {
            p.fillRect(QRectF(21,y+4,1158,1),tint(muted,58));
            y += 8;
        }
        const qreal reveal = phase(m_progress,.12+.047*index,.48);
        const qreal sweep = m_progress > 1 ? (m_progress-1-index*.06)/.92
                                           : (m_progress-.33-.06*index)/.59;
        p.save();
        p.translate(0,y+step/2+(1-reveal)*7);
        p.setOpacity(reveal);
        for (bool b : {false,true}) {
            const int n = b ? m.blue : m.red;
            const int other = b ? m.red : m.blue;
            const auto align = b ? right : left;
            const auto side = b ? blue : red;
            if (count) {
                tally(p,m.icon,b,n,other,reveal);
            } else {
                const qreal ratio = n > 0 && other >= 0 ? qreal(n)/qMax(n,other) : 0;
                comparison(p,b,primary,ratio*reveal,sweep);
            }
            const auto value = valueText(n);
            const int px = value.size()>7 ? 17 : value.size()>5 ? 24 : primary ? 36 : 29;
            const QRectF box(b ? 1048. : 40.,-26,112,52);
            label(p,box,value,px,n<0 ? muted : text,align,true,true);
            if (n > other && other >= 0) {
                const auto delta = "+" + valueText(n-other);
                const QRectF diff(b ? 971. : 154.,-20,75,40);
                label(p,diff,delta,delta.size()>7 ? 13 : 18,
                      primary ? side.lighter(127) : side,align,true,true);
            }
        }
        const qreal cy = m.decisive ? -11 : 0;
        const auto ink = m.decisive ? gold : text;
        insignia(p,m.icon,{531,cy},m.decisive ? gold : muted);
        label(p,{555,cy-18,145,36},m.title,primary ? 21 : 19,ink,left,primary||m.decisive);
        if (m.decisive) label(p,{555,4,145,24},"判胜依据",14,gold,left);
        p.restore();
        y+=step;
        ++index;
    }
}
