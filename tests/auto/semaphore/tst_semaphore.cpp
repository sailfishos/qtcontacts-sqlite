// SPDX-License-Identifier: BSD-3-Clause

#include "../../../src/engine/semaphore_p.h"

#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryFile>
#include <QtTest>

#include <errno.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/sem.h>

namespace {

// Reserve a private test key before using Semaphore, and remove only the
// semaphore set created by this test, even if a test assertion fails.
class TestSemaphoreSet
{
public:
    explicit TestSemaphoreSet(const char *path)
        : m_id(-1)
    {
        const key_t key = ::ftok(path, 1);
        if (key != static_cast<key_t>(-1))
            m_id = ::semget(key, 1, IPC_CREAT | IPC_EXCL | 0600);
    }

    ~TestSemaphoreSet()
    {
        if (m_id != -1)
            ::semctl(m_id, 0, IPC_RMID);
    }

    bool isValid() const { return m_id != -1; }

    bool setValue(int value)
    {
        union {
            int val;
            struct semid_ds *buf;
            unsigned short *array;
        } arg;
        arg.val = value;
        return ::semctl(m_id, 0, SETVAL, arg) != -1;
    }

private:
    Q_DISABLE_COPY(TestSemaphoreSet)
    int m_id;
};

} // namespace

class tst_Semaphore : public QObject
{
    Q_OBJECT

private slots:
    void timedWait_data();
    void timedWait();
};

void tst_Semaphore::timedWait_data()
{
    QTest::addColumn<int>("waitMs");
    QTest::newRow("subsecond") << 100;
    QTest::newRow("over-one-second") << 1100;
}

void tst_Semaphore::timedWait()
{
    QFETCH(int, waitMs);

    QTemporaryFile keyFile;
    QVERIFY(keyFile.open());
    const QByteArray identifier = QFile::encodeName(keyFile.fileName());

    TestSemaphoreSet set(identifier.constData());
    QVERIFY2(set.isValid(), ::strerror(errno));
    QVERIFY2(set.setValue(0), ::strerror(errno));

    Semaphore semaphore(identifier.constData(), 0);
    QVERIFY(semaphore.isValid());
    QCOMPARE(semaphore.value(), 0);

    // An unavailable semaphore must not succeed or expire prematurely.
    QElapsedTimer timer;
    timer.start();
    QVERIFY(!semaphore.decrement(0, true, waitMs));
    const qint64 elapsed = timer.elapsed();
    // Allow a small clock granularity margin, but no scheduling-dependent
    // upper bound on a busy system.
    QVERIFY2(elapsed >= waitMs - 10,
             qPrintable(QStringLiteral("Waited %1 ms instead of %2 ms")
                        .arg(elapsed).arg(waitMs)));
    QCOMPARE(semaphore.value(), 0);

    // The nonblocking and uncontended paths must still behave normally.
    QVERIFY(!semaphore.decrement(0, false));
    QVERIFY(semaphore.increment(0, false));
    QVERIFY(semaphore.decrement(0, true, waitMs));
    QCOMPARE(semaphore.value(), 0);
}

QTEST_APPLESS_MAIN(tst_Semaphore)

#include "tst_semaphore.moc"
