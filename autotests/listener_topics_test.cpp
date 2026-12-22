/*
 * Listener topics test
 *
 * Sends listener events to MycroftController over the core bus WebSocket and
 * checks the listening state, for the recognizer_loop:* names and for the
 * OVOS-AUDIO-IN-1 names. A recent ovos-bus-client puts both names of one event
 * on the wire.
 */

#include <QtTest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QWebSocket>
#include <QWebSocketServer>
#include "../import/mycroftcontroller.h"

class ListenerTopicsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void testListeningState_data();
    void testListeningState();

private:
    void sendAndWait(const QStringList &topics);

    QWebSocketServer m_server{QStringLiteral("core"), QWebSocketServer::NonSecureMode};
    QWebSocket *m_socket = nullptr;
    MycroftController *m_controller = nullptr;
};

void ListenerTopicsTest::initTestCase()
{
    QVERIFY2(m_server.listen(QHostAddress::Any, 8181), qPrintable(m_server.errorString()));
    m_controller = MycroftController::instance();
    QSignalSpy connectionSpy(&m_server, &QWebSocketServer::newConnection);
    m_controller->start();
    QVERIFY(connectionSpy.wait());
    m_socket = m_server.nextPendingConnection();
    QTRY_COMPARE(m_controller->status(), MycroftController::Open);
}

void ListenerTopicsTest::sendAndWait(const QStringList &topics)
{
    QSignalSpy receivedSpy(m_controller, &MycroftController::intentRecevied);
    for (const auto &topic : topics) {
        const QJsonObject message{{QStringLiteral("type"), topic},
                                  {QStringLiteral("data"), QJsonObject()},
                                  {QStringLiteral("context"), QJsonObject()}};
        m_socket->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
    }
    QTRY_COMPARE(receivedSpy.count(), topics.count());
}

void ListenerTopicsTest::testListeningState_data()
{
    QTest::addColumn<QStringList>("topics");
    QTest::addColumn<bool>("listening");

    const QString wakeword = QStringLiteral("recognizer_loop:wakeword");
    const QString recordBegin = QStringLiteral("recognizer_loop:record_begin");
    const QString recordEnd = QStringLiteral("recognizer_loop:record_end");
    const QString specWakeword = QStringLiteral("ovos.listener.wakeword");
    const QString specStarted = QStringLiteral("ovos.listener.record.started");
    const QString specEnded = QStringLiteral("ovos.listener.record.ended");

    QTest::newRow("wakeword") << QStringList{wakeword} << true;
    QTest::newRow("wakeword_spec") << QStringList{specWakeword} << true;
    QTest::newRow("record_begin") << QStringList{recordBegin} << true;
    QTest::newRow("record_begin_spec") << QStringList{specStarted} << true;
    QTest::newRow("record_begin_both") << QStringList{specStarted, recordBegin} << true;
    QTest::newRow("record_end") << QStringList{recordEnd} << false;
    QTest::newRow("record_end_spec") << QStringList{specEnded} << false;
    QTest::newRow("record_end_both") << QStringList{specEnded, recordEnd} << false;
}

void ListenerTopicsTest::testListeningState()
{
    QFETCH(QStringList, topics);
    QFETCH(bool, listening);

    // Start each row from the opposite state.
    sendAndWait({listening ? QStringLiteral("recognizer_loop:record_end")
                           : QStringLiteral("recognizer_loop:wakeword")});
    QCOMPARE(m_controller->isListening(), !listening);

    QSignalSpy listeningSpy(m_controller, &MycroftController::isListeningChanged);
    sendAndWait(topics);
    QEXPECT_FAIL("wakeword_spec", "mycroft-gui-qt6#9", Abort);
    QEXPECT_FAIL("record_begin_spec", "mycroft-gui-qt6#9", Abort);
    QEXPECT_FAIL("record_end_spec", "mycroft-gui-qt6#9", Abort);
    QCOMPARE(m_controller->isListening(), listening);
    QVERIFY(!listeningSpy.isEmpty());
}

QTEST_GUILESS_MAIN(ListenerTopicsTest)
#include "listener_topics_test.moc"
