/*****************************************************************************
 * Copyright (C) 2024 VLC authors and VideoLAN
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * ( at your option ) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston MA 02110-1301, USA.
 *****************************************************************************/

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "../maininterface/navigationmodel.hpp"
#include "vlc_stub_modules.hpp"

#include <memory>
#include <vector>

#include <QCoreApplication>
#include <QTest>
#include <QAbstractItemModelTester>
#include <QSignalSpy>

class TestVLCNavigationModel : public QObject
{
    Q_OBJECT

private:
    enum NodeState {
        Leaf = 0,
        Closed = 2,
        Opened = 3
    };

    bool compareRow(int row,
                    const char* title, const char* title_str,
                    NodeState state, const char*  state_str,
                    //bool expandable, const char*  expandable_str,
                    //bool expanded, const char*  expanded_str,
                    int line )
    {
        if (!QTest::qCompare(m_model->data(m_model->index(row), NavigationModel::TITLE), title, "title", "title", __FILE__, __LINE__))\
                return false;

        if (!QTest::qCompare(
                m_model->data(m_model->index(row), NavigationModel::TITLE), title,
                "title", title_str,
                __FILE__, line))
            return false;

        if (!QTest::qCompare(
                m_model->data(m_model->index(row), NavigationModel::EXPANDABLE), !!(state & 2),
                "expandable", state_str,
                __FILE__, line))
            return false;

        if (!QTest::qCompare(
                m_model->data(m_model->index(row), NavigationModel::EXPANDED), !!(state & 1),
                "expanded", state_str,
                __FILE__, line))
            return false;

        return true;
    }
#define COMPARE_ROW(row, title, state) do {\
    if (!compareRow(row, title, #title, state, #state, __LINE__))\
        return;\
} while (false)


    bool verif_inserted(
        int first, const char* first_str,
        int last, const char* last_str,
        int line)
    {
        if (!QTest::qCompare(
                m_insertedSpy->size(), 1,
               "m_insertedSpy->size", "1",
                __FILE__, line))
            return false;
        QList<QVariant> arguments = m_insertedSpy->takeFirst();
        if (!QTest::qCompare(
                arguments[1].toInt(), first,
               "inserted first", first_str,
                __FILE__, line))
            return false;
        if (!QTest::qCompare(
                arguments[2].toInt(), last,
               "inserted last", last_str,
                __FILE__, line))
            return false;
        return true;
    }

#define VERIFY_INSERTED(first, last) do { \
    if (!verif_inserted(first,#first, last, #last, __LINE__))\
        return;\
} while (false)
#define VERIFY_NOT_INSERTED QCOMPARE(m_insertedSpy->size(), 0)

    bool verif_removed(
        int first, const char* first_str,
        int last, const char* last_str,
        int line)
    {
        if (!QTest::qCompare(
                m_removedSpy->size(), 1,
               "m_removedSpy->size", "1",
                __FILE__, line))
            return false;

        QList<QVariant> arguments = m_removedSpy->takeFirst();
        if (!QTest::qCompare(
                arguments[1].toInt(), first,
               "removed first", first_str,
                __FILE__, line))
            return false;
        if (!QTest::qCompare(
                arguments[2].toInt(), last,
               "removed last", last_str,
                __FILE__, line))
            return false;
        return true;
    }

#define VERIFY_REMOVED(first, last) do { \
    if (!verif_removed(first,#first, last, #last, __LINE__))\
        return;\
} while (false)
#define VERIFY_NOT_REMOVED QCOMPARE(m_removedSpy->size(), 0)

    void initWithMedialib(bool hasMedialib) {
        m_model->classBegin();
        m_model->setHasMedialib(hasMedialib);
        m_model->componentComplete();
    }

    // The rows expected with a media library: Music is above Video and only
    // one entry can be opened at a time (the sub-items of Music are listed
    // here, in the order of the menu).
    bool verifyRows(bool musicOpened, bool videoOpened, int line)
    {
        struct Row { const char* title; NodeState state; };
        std::vector<Row> rows;
        rows.push_back({"Home", Leaf});
        rows.push_back({"Music", musicOpened ? Opened : Closed});
        if (musicOpened)
            for (const char* title : {"Composers", "Genres", "Albums", "Artists",
                                      "Conductors", "Ensembles", "Tracks", "Radio", "Playlists"})
                rows.push_back({title, Leaf});
        rows.push_back({"Video", videoOpened ? Opened : Closed});
        if (videoOpened)
            for (const char* title : {"All", "Playlists"})
                rows.push_back({title, Leaf});
        rows.push_back({"Browse", Leaf});
        rows.push_back({"Discover", Closed});

        if (!QTest::qCompare(m_model->rowCount(), int(rows.size()),
                             "m_model->rowCount()", "expected rows", __FILE__, line))
            return false;
        for (size_t i = 0; i < rows.size(); ++i)
            if (!compareRow(int(i), rows[i].title, rows[i].title, rows[i].state, "state", line))
                return false;
        return true;
    }
#define VERIFY_ROWS(musicOpened, videoOpened) do { \
    if (!verifyRows(musicOpened, videoOpened, __LINE__))\
        return;\
} while (false)

    // Row indices with everything closed, and with Music opened
    static constexpr int HOME = 0, MUSIC = 1, VIDEO = 2, BROWSE = 3;
    static constexpr int MUSIC_CHILDREN = 8, VIDEO_CHILDREN = 2;

private slots:
    void initTestCase() {
        m_env = std::make_unique<VLCTestingEnv>();
        QVERIFY(m_env->init());
    }

    void cleanupTestCase() {
        m_env.reset();
    }

    void init() {
        //m_medialib = std::make_unique<MediaLib>(m_env->intf, nullptr);
        m_model = std::make_unique<NavigationModel>();
        new QAbstractItemModelTester(m_model.get(), m_model.get());

        m_insertedSpy = std::make_unique<QSignalSpy>(m_model.get(), &QAbstractItemModel::rowsAboutToBeInserted);
        m_removedSpy = std::make_unique<QSignalSpy>(m_model.get(), &QAbstractItemModel::rowsAboutToBeRemoved);
    }

    void cleanup() {
        m_model.reset();
        //m_medialib.reset();
    }

    void testInitialValues() {
        initWithMedialib(true);
        //all is collapsed
        VERIFY_ROWS(false, false);
        QCOMPARE(m_model->rowCount(), 5);
    }

    void testInitialValuesNoML() {
        initWithMedialib(false);
        //all is collapsed
        QCOMPARE(m_model->rowCount(), 3);
        int i = 0;
        COMPARE_ROW(i++, "Home", Leaf);
        COMPARE_ROW(i++, "Browse", Leaf);
        COMPARE_ROW(i++, "Discover", Closed);
    }

    void testExpandOOB() {
        initWithMedialib(true);
        QVERIFY(m_model->setData(m_model->index(VIDEO), true, NavigationModel::EXPANDED));
        QCOMPARE(m_model->rowCount(), 7);
        QVERIFY(!m_model->setData(m_model->index(7), true, NavigationModel::EXPANDED));
        QVERIFY(!m_model->setData(m_model->index(7), false, NavigationModel::EXPANDED));
    }

    void testExpandExpandedOOB() {
        initWithMedialib(true);
        QVERIFY(!m_model->setData(m_model->index(5), true, NavigationModel::EXPANDED));
        QVERIFY(!m_model->setData(m_model->index(5), false, NavigationModel::EXPANDED));
    }

    void testExpandVideo() {
        initWithMedialib(true);
        QVERIFY(m_model->setData(m_model->index(VIDEO), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 7);
        VERIFY_INSERTED(VIDEO + 1, VIDEO + VIDEO_CHILDREN);
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(false, true);
    }

    void testURI()
    {
        initWithMedialib(true);
        //expand video
        QVERIFY(m_model->setData(m_model->index(VIDEO), true, NavigationModel::EXPANDED));
        QCOMPARE(m_model->rowCount(), 7);

        QStringList homeUri = {"home"};
        QCOMPARE(
            m_model->data(m_model->index(HOME), NavigationModel::URI),
            homeUri
            );

        QStringList musicUri = {"music"};
        QCOMPARE(
            m_model->data(m_model->index(MUSIC), NavigationModel::URI),
            musicUri
            );

        QStringList videoUri = {"video"};
        QCOMPARE(
            m_model->data(m_model->index(VIDEO), NavigationModel::URI),
            videoUri
            );

        QStringList videoALLUri = {"video", "all"};
        QCOMPARE(
            m_model->data(m_model->index(VIDEO + 1), NavigationModel::URI),
            videoALLUri
            );
    }

    void testURIMusic()
    {
        initWithMedialib(true);
        //expand music
        QVERIFY(m_model->setData(m_model->index(MUSIC), true, NavigationModel::EXPANDED));

        // Composers is the first sub-item, Genres the second
        QStringList composersUri = {"music", "composers"};
        QCOMPARE(
            m_model->data(m_model->index(MUSIC + 1), NavigationModel::URI),
            composersUri
            );
        QStringList genresUri = {"music", "genres"};
        QCOMPARE(
            m_model->data(m_model->index(MUSIC + 2), NavigationModel::URI),
            genresUri
            );
    }

    void testExpandMusic() {
        initWithMedialib(true);
        QVERIFY(m_model->setData(m_model->index(MUSIC), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 13);
        VERIFY_INSERTED(MUSIC + 1, MUSIC + MUSIC_CHILDREN);
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(true, false);
    }

    void testExpandMusicTwice() {
        initWithMedialib(true);
        QVERIFY(m_model->setData(m_model->index(MUSIC), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 13);
        VERIFY_INSERTED(MUSIC + 1, MUSIC + MUSIC_CHILDREN);
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(true, false);

        QVERIFY(m_model->setData(m_model->index(MUSIC), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 13);
        VERIFY_NOT_INSERTED;
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(true, false);
    }

    void testExpandBrowse() {
        initWithMedialib(true);
        QVERIFY(m_model->setData(m_model->index(BROWSE), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 5);
        VERIFY_NOT_INSERTED;
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(false, false);
    }

    void testRetractBrowse() {
        initWithMedialib(true);
        QVERIFY(m_model->setData(m_model->index(BROWSE), false, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 5);
        VERIFY_NOT_INSERTED;
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(false, false);
    }

    void testExpandVideoRetractVideo() {
        initWithMedialib(true);
        QVERIFY(m_model->setData(m_model->index(VIDEO), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 7);
        VERIFY_INSERTED(VIDEO + 1, VIDEO + VIDEO_CHILDREN);
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(false, true);

        QVERIFY(m_model->setData(m_model->index(VIDEO), false, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 5);
        VERIFY_REMOVED(VIDEO + 1, VIDEO + VIDEO_CHILDREN);
        VERIFY_NOT_INSERTED;
        VERIFY_ROWS(false, false);
    }

    void testExpandVideoRetractAll() {
        initWithMedialib(true);
        QVERIFY(m_model->setData(m_model->index(VIDEO), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 7);
        VERIFY_INSERTED(VIDEO + 1, VIDEO + VIDEO_CHILDREN);
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(false, true);

        QVERIFY(!m_model->setData(m_model->index(8), false, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 7);
        VERIFY_NOT_INSERTED;
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(false, true);
    }


    void testExpandVideoExpandAudio() {
        initWithMedialib(true);
        QVERIFY(m_model->setData(m_model->index(VIDEO), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 7);
        VERIFY_INSERTED(VIDEO + 1, VIDEO + VIDEO_CHILDREN);
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(false, true);

        // Music is above Video: opening it closes Video
        QVERIFY(m_model->setData(m_model->index(MUSIC), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 13);
        VERIFY_REMOVED(VIDEO + 1, VIDEO + VIDEO_CHILDREN);
        VERIFY_INSERTED(MUSIC + 1, MUSIC + MUSIC_CHILDREN);
        VERIFY_ROWS(true, false);
    }

    void testExpandVideoRetractAudio() {
        initWithMedialib(true);
        QVERIFY(m_model->setData(m_model->index(VIDEO), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 7);
        VERIFY_INSERTED(VIDEO + 1, VIDEO + VIDEO_CHILDREN);
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(false, true);

        // Music is not opened, retracting it changes nothing
        QVERIFY(m_model->setData(m_model->index(MUSIC), false, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 7);
        VERIFY_NOT_INSERTED;
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(false, true);
    }

    void testExpandVideoExpandHome() {
        initWithMedialib(true);
        QVERIFY(m_model->setData(m_model->index(VIDEO), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 7);
        VERIFY_INSERTED(VIDEO + 1, VIDEO + VIDEO_CHILDREN);
        VERIFY_NOT_REMOVED;
        VERIFY_ROWS(false, true);

        QVERIFY(m_model->setData(m_model->index(HOME), true, NavigationModel::EXPANDED));

        QCOMPARE(m_model->rowCount(), 5);
        VERIFY_NOT_INSERTED;
        VERIFY_REMOVED(VIDEO + 1, VIDEO + VIDEO_CHILDREN);
        VERIFY_ROWS(false, false);
    }


private:
    std::unique_ptr<VLCTestingEnv> m_env;
    std::unique_ptr<NavigationModel> m_model;
    std::unique_ptr<QSignalSpy> m_insertedSpy;
    std::unique_ptr<QSignalSpy> m_removedSpy;
};


QTEST_GUILESS_MAIN(TestVLCNavigationModel)
#include "test_navigation_model.moc"
