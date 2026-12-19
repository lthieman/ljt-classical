/*****************************************************************************
 * mlradio.hpp: LJT-Classical radio mode (desktop side)
 *****************************************************************************
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * ( at your option ) any later version.
 *****************************************************************************/
#ifndef MLRADIO_HPP
#define MLRADIO_HPP

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqmlregistration.h>

#include "playlist/media.hpp"

class MediaLib;
class PlayerController;
class VLCTime;
class VLCDuration;
namespace vlc { namespace playlist { class PlaylistController; } }

struct RadioTrack
{
    QString mrl;
    qint64 id = 0;
    qint64 durationMs = 0;
};
struct RadioPiece
{
    int seq = 0;
    qint64 work = 0;       // 0 for a track that belongs to no work
    qint64 station = 0;
    QString title;
    QVector<RadioTrack> tracks;
    qint64 totalMs = 0;
};
/* What the library chose, with the queue entries to play it */
struct RadioPick
{
    bool ok = false;
    RadioPiece piece;
    QVector<vlc::playlist::Media> medias;
};

/**
 * A radio session: the library chooses one piece after another (a work, from
 * its first movement to its last, or a single track), the session queues them
 * in the play queue and tells the library what the listener did with each one
 * (finished it, skipped it, thumbs up or down, asked for another recording).
 * The library keeps a score for each piece from that and plays what is liked.
 *
 * Skipping needs no special button: leaving a piece before its end by any
 * means (Next, a click in the queue) counts as a skip, at the share heard.
 */
class RadioSession : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(bool active READ active NOTIFY activeChanged FINAL)
    Q_PROPERTY(QVariantList stations READ stations NOTIFY stationsChanged FINAL)
    /* what a station can be limited to (names), for the station editor */
    Q_PROPERTY(int mood READ mood NOTIFY moodChanged FINAL)
    Q_PROPERTY(QStringList genres READ genres NOTIFY choicesChanged FINAL)
    Q_PROPERTY(QStringList composers READ composers NOTIFY choicesChanged FINAL)
    Q_PROPERTY(QString stationName READ stationName NOTIFY activeChanged FINAL)
    Q_PROPERTY(bool liked READ liked NOTIFY likedChanged FINAL)
    Q_PROPERTY(bool canChangeVersion READ canChangeVersion NOTIFY pieceChanged FINAL)
    Q_PROPERTY(QString pieceTitle READ pieceTitle NOTIFY pieceChanged FINAL)
    /* a short sentence about what just happened ("Nothing to play", ...) */
    Q_PROPERTY(QString message READ message NOTIFY messageChanged FINAL)

public:
    RadioSession(MediaLib* mediaLib, vlc::playlist::PlaylistController* playlist,
                 PlayerController* player, QObject* parent = nullptr);

    Q_INVOKABLE void refreshStations();
    Q_INVOKABLE void refreshChoices();
    /* The mood the listener declared (0 for none), which lapses by itself after about three hours */
    Q_INVOKABLE void refreshMood();
    Q_INVOKABLE void setMood(int mood);
    /* An empty genre / composer, or a negative category, means "any" */
    Q_INVOKABLE void createStation(const QString& name, const QString& genre,
                                   const QString& composer, int category);
    Q_INVOKABLE void deleteStation(qint64 stationId);
    Q_INVOKABLE void start(qint64 stationId);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void thumbUp();
    Q_INVOKABLE void thumbDown();
    Q_INVOKABLE void anotherVersion();
    /* Opens a window telling why the piece being played is played as often as it is,
     * with the score, the circumstances and the history, and a way to set the
     * rating by hand */
    Q_INVOKABLE void whyThisPiece();
    /* Opens a window to add stations and to remove the ones added by hand */
    Q_INVOKABLE void manageStations();

    bool active() const { return m_active; }
    QVariantList stations() const { return m_stations; }
    int mood() const { return m_mood; }
    QStringList genres() const { return m_genres; }
    QStringList composers() const { return m_composers; }
    QString stationName() const { return m_stationName; }
    bool liked() const { return m_liked; }
    bool canChangeVersion() const;
    QString pieceTitle() const;
    QString message() const { return m_message; }

signals:
    void activeChanged();
    void stationsChanged();
    void choicesChanged();
    void moodChanged();
    void likedChanged();
    void pieceChanged();
    void messageChanged();

private:
    static QStringList categoryNames();
    static QString describeStation(const QString& filterJson);

    struct Where { int piece = -1; int track = -1; };

    void onCurrentItemChanged();
    void onPosition(const VLCTime& time);
    Where locate(const QString& mrl) const;
    int pieceBySeq(int seq) const;
    double fraction(const RadioPiece& piece, int track, qint64 trackMs) const;
    void record(const RadioPiece& piece, int action, double fraction);
    void leavePiece(bool handled);
    void queueNext(bool play);
    void takePick(RadioPick& pick, bool play);
    void showMessage(const QString& text);
    int playlistIndexOf(const QString& mrl) const;
    void setLiked(bool v);

    MediaLib* m_mediaLib;
    vlc::playlist::PlaylistController* m_playlist;
    PlayerController* m_player;

    bool m_active = false;
    bool m_starting = false;
    bool m_fetching = false;
    QVariantList m_stations;
    int m_mood = 0;
    QStringList m_genres;
    QStringList m_composers;
    qint64 m_station = 0;
    QString m_stationName;
    QString m_message;
    bool m_liked = false;

    QVector<RadioPiece> m_pieces;
    int m_seq = 0;
    int m_curSeq = 0;       // the piece being played (0: none)
    int m_curTrack = 0;
    qint64 m_trackMaxMs = 0;  // furthest point reached in the playing track
    bool m_leaveHandled = false;
};

#endif
