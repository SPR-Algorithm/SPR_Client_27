#ifndef GAMERESULTWIDGET_H
#define GAMERESULTWIDGET_H

#include <QWidget>
#include <QPainter>
#include <QPixmap>
#include <QStringList>
#include <QMap>
#include <QVariantAnimation>
#include <QPointer>
#include <QTimer>
#include <QSoundEffect>
#include <QKeyEvent>
#include <QPushButton>

class GameResultWidget : public QWidget
{
    Q_OBJECT

public:
    enum GameResult {
        RedWin,
        BlueWin,
        Draw,
        Terminated
    };

    enum WinReason {
        BaseDestroyed,
        TimeUp,
        Surrender,
        RefereeTerminated
    };

    // 单机器人统计
    struct RobotStats {
        QString name;
        int currentHP;
        int maxHP;
        int damageDealt;
        int damageTaken;
        int kills;
        int deaths;
        bool isAlive;

        RobotStats() : currentHP(0), maxHP(0), damageDealt(0), damageTaken(0), kills(0), deaths(0), isAlive(true) {}
    };

    explicit GameResultWidget(QWidget *parent = nullptr);

    void showResult(GameResult result, WinReason reason = TimeUp);
    GameResult displayedResult() const { return m_result; }
    void setResolutionViewport(const QSize &viewport);
    QSize resolutionViewport() const { return m_resolutionViewport; }
    static QSize designSize() { return QSize(1200, 800); }
    void setPlayVictoryOnShow(bool enabled) { m_playVictoryOnShow = enabled; }
    bool playVictoryOnShow() const { return m_playVictoryOnShow; }
    void setGameData(int redScore, int blueScore, int round, const QString& gameTime);
    void setTeamData(const QString& redTeam, const QString& blueTeam,
                     const QString& redSchool, const QString& blueSchool);
    void setSettlementReason(const QString &reason) { m_settlementReason = reason; update(); }
    void setDetailedStats(const QMap<QString, QVariant>& stats);
    void setRobotStats(const QMap<int, RobotStats>& redRobots, const QMap<int, RobotStats>& blueRobots);
    void setSoundVolume(qreal volume); //设置音量
    void dismissResult(); // 只关闭本地战报，不改变裁判系统比赛状态。
    void setEnhancedGameStats(int redBaseHP, int blueBaseHP, int redOutpostHP, int blueOutpostHP,
                             int redSentryHP, int blueSentryHP, int redEnergyActivations,
                             int blueEnergyActivations, const QString& mvpPlayer);

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void setupUI();
    void drawHeader(QPainter& painter);
    void drawStatsComparison(QPainter& painter);
    QSize scaledContentSize() const;
    void resizeToScaledContent();
    QPushButton *m_closeButton = nullptr;

    QPointer<QWidget> m_scrim;
    QVariantAnimation m_reveal;
    qreal m_progress = 1;
    QVariantMap m_detail;
    QPixmap portrait(const QString &path);
    void startReveal();

    // 结算动画资源
    void loadVictoryFrames(GameResult result);
    QStringList m_victoryFramePaths;
    QPixmap m_currentFramePixmap;
    QTimer* m_frameTimer;
    int m_currentFrameIndex;

    // 战报数据
    QMap<QString, QPixmap> m_iconCache;
    bool m_showStats;
    QSize m_resolutionViewport = QSize(1920, 1080);
    GameResult m_result;
    WinReason m_reason;
    int m_redScore;
    int m_blueScore;
    int m_round;
    QString m_gameTime;
    QString m_settlementReason;
    QString m_redTeam;
    QString m_blueTeam;
    QString m_redSchool;
    QString m_blueSchool;

    // 音效
    QSoundEffect* m_victorySound;
    bool m_playVictoryOnShow = true; // 默认播放，可由外部显式关闭。

    // 两队机器人统计
    QMap<int, RobotStats> m_redRobots;
    QMap<int, RobotStats> m_blueRobots;

    // 其他比赛统计
    int m_redBaseHP;
    int m_blueBaseHP;
    int m_redOutpostHP;
    int m_blueOutpostHP;
    int m_redSentryHP;
    int m_blueSentryHP;
    int m_redEnergyActivations;
    int m_blueEnergyActivations;
    QString m_mvpPlayer;

    // 入场后间歇扫光，停留阅读时不逐帧刷新。
    QTimer m_reflectionDelay;

signals:
    void closeRequested();
};

#endif // GAMERESULTWIDGET_H
