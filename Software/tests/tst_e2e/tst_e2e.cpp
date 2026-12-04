// End-to-end: the real window, a real QSerialPort and a real tty (a pseudo-terminal pair),
// with the fake firmware answering on the other end. Linux only.
#include <QApplication>
#include <QComboBox>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QTimer>
#include <QDir>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRandomGenerator>
#include <QCheckBox>
#include <QSettings>
#include <QSocketNotifier>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QtTest>

#include "fakefirmware.h"
#include "helpdialog.h"
#include "mainwindow.h"

#ifdef Q_OS_LINUX
#include <pty.h>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace {

QByteArray randomBytes(int n, quint32 seed)
{
    QRandomGenerator g(seed);
    QByteArray b(n, 0);
    for (int i = 0; i < n; ++i)
        b[i] = static_cast<char>(g.bounded(256));
    return b;
}

bool writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size();
}

QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

} // namespace

class TstE2E : public QObject
{
    Q_OBJECT

    // ---- pseudo-terminal wired to the fake firmware ----
    int m_master = -1;
    int m_slave = -1;
    QString m_slaveName;
    QSocketNotifier *m_notifier = nullptr;
    QSocketNotifier *m_writeNotifier = nullptr;
    QByteArray m_toDevice;   // firmware answers not yet accepted by the pty
    FakeFirmware *m_fw = nullptr;
    MainWindow *m_win = nullptr;
    QTemporaryDir m_dir;
    QTemporaryDir m_settingsDir;

    // dialog scripting
    QString m_nextOpen;
    QStringList m_openQueue;
    QString m_nextSave;
    QList<QPair<QString, QString>> m_confirms;
    bool m_confirmAnswer = true;

    int m_fwReplies() { return m_fw->replyCount(); }
    template <class T> T *w(const char *name) { return m_win->findChild<T *>(name); }
    QString logText() { return w<QPlainTextEdit>("logView")->toPlainText(); }
    bool enabled(const char *name) { return w<QPushButton>(name)->isEnabled(); }

    void startFixture()
    {
#ifdef Q_OS_LINUX
        char name[256] = {};
        QVERIFY(openpty(&m_master, &m_slave, name, nullptr, nullptr) == 0);
        struct termios t;
        tcgetattr(m_slave, &t);
        cfmakeraw(&t);
        tcsetattr(m_slave, TCSANOW, &t);
        m_slaveName = QString::fromLocal8Bit(name);

        ::fcntl(m_master, F_SETFL, ::fcntl(m_master, F_GETFL) | O_NONBLOCK);
        m_fw = new FakeFirmware(this);
        m_notifier = new QSocketNotifier(m_master, QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this, [this]() {
            char buf[4096];
            const ssize_t n = ::read(m_master, buf, sizeof buf);
            if (n > 0)
                m_fw->write(buf, n);
        });
        // A pty accepts only a few KiB at a time: queue the answers and flush when writable.
        m_writeNotifier = new QSocketNotifier(m_master, QSocketNotifier::Write, this);
        m_writeNotifier->setEnabled(false);
        auto flush = [this]() {
            while (m_master >= 0 && !m_toDevice.isEmpty()) {
                const ssize_t n = ::write(m_master, m_toDevice.constData(), static_cast<size_t>(m_toDevice.size()));
                if (n <= 0)
                    break;
                m_toDevice.remove(0, static_cast<int>(n));
            }
            if (m_writeNotifier)
                m_writeNotifier->setEnabled(m_master >= 0 && !m_toDevice.isEmpty());
        };
        connect(m_writeNotifier, &QSocketNotifier::activated, this, flush);
        connect(m_fw, &QIODevice::readyRead, this, [this, flush]() {
            m_toDevice.append(m_fw->readAll());
            flush();
        });

        qputenv("MD_REWRITER_EXTRA_PORT", m_slaveName.toLocal8Bit());
        m_win = new MainWindow;
        MainWindow::DialogHooks hooks;
        hooks.openFile = [this](const QString &, const QString &) {
            if (!m_openQueue.isEmpty())
                return m_openQueue.takeFirst();
            return m_nextOpen;
        };
        hooks.saveFile = [this](const QString &, const QString &) { return m_nextSave; };
        hooks.confirm = [this](const QString &t, const QString &x) {
            m_confirms.append({t, x});
            return m_confirmAnswer;
        };
        m_win->setDialogHooks(hooks);
        m_win->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_win));
#endif
    }

    void stopFixture()
    {
        delete m_win;
        m_win = nullptr;
        delete m_notifier;
        m_notifier = nullptr;
        delete m_writeNotifier;
        m_writeNotifier = nullptr;
        m_toDevice.clear();
        delete m_fw;
        m_fw = nullptr;
#ifdef Q_OS_LINUX
        if (m_master >= 0) ::close(m_master);
        if (m_slave >= 0) ::close(m_slave);
#endif
        m_master = m_slave = -1;
        m_confirms.clear();
        m_confirmAnswer = true;
        m_nextOpen.clear();
        m_nextSave.clear();
        m_openQueue.clear();
    }

    void connectDevice()
    {
        auto *combo = w<QComboBox>("portCombo");
        const int idx = combo->findData(m_slaveName);
        QVERIFY2(idx >= 0, "the test tty must be offered in the port list");
        combo->setCurrentIndex(idx);
        QTest::mouseClick(w<QPushButton>("connectButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Device identified"), 5000);
        QVERIFY(enabled("readRomButton"));
    }

private slots:
    void initTestCase()
    {
#ifndef Q_OS_LINUX
        QSKIP("pseudo-terminals are Linux specific");
#endif
        QCoreApplication::setOrganizationName("MDRewriterTest");
        QCoreApplication::setApplicationName("e2e");
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, m_settingsDir.path());
        QVERIFY(m_dir.isValid());
    }

    void init() { startFixture(); }
    void cleanup() { stopFixture(); }

    void startsDisconnectedWithOnlyConnectionEnabled()
    {
        QVERIFY(w<QComboBox>("portCombo")->findData(m_slaveName) >= 0);
        QVERIFY(enabled("connectButton"));
        for (const char *n : {"detectButton", "readRomButton", "writeRomButton", "readSaveButton", "writeSaveButton", "eraseSizeButton", "eraseAllButton", "cancelButton"})
            QVERIFY2(!enabled(n), n);
        QVERIFY(enabled("compareButton"));   // needs no device
        QVERIFY(m_win->statusBar()->findChild<QLabel *>()->text().contains("Not connected"));
    }

    void connectEnablesActionsAndDisconnectDisables()
    {
        connectDevice();
        for (const char *n : {"detectButton", "readRomButton", "writeRomButton", "readSaveButton", "writeSaveButton", "eraseSizeButton", "eraseAllButton"})
            QVERIFY2(enabled(n), n);
        QVERIFY(!enabled("cancelButton"));
        QVERIFY(m_win->statusBar()->findChild<QLabel *>()->text().contains("Connected to"));
        QCOMPARE(w<QPushButton>("connectButton")->text().remove('&'), QString("Disconnect"));
        QTest::mouseClick(w<QPushButton>("connectButton"), Qt::LeftButton);
        QVERIFY(!enabled("readRomButton"));
        QVERIFY(logText().contains("Device disconnected"));
    }

    void detect()
    {
        connectDevice();
        QTest::mouseClick(w<QPushButton>("detectButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("MX29LV640EB MD FLASH CART"), 5000);
        QTRY_VERIFY(enabled("detectButton"));
    }

    void readRomToFile()
    {
        m_fw->rom = randomBytes(0x80000, 1);
        m_fw->setFragmentation(512, 3);
        connectDevice();
        w<QComboBox>("romSizeCombo")->setCurrentIndex(0);
        m_nextSave = m_dir.filePath("dump.bin");
        QTest::mouseClick(w<QPushButton>("readRomButton"), Qt::LeftButton);
        // while running: only Cancel is usable
        QTRY_VERIFY_WITH_TIMEOUT(!enabled("readRomButton"), 2000);
        QVERIFY(enabled("cancelButton"));
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Saved to"), 20000);
        QCOMPARE(readFile(m_nextSave), m_fw->rom);
        QCOMPARE(w<QProgressBar>("progressBar")->value(), 100);
        QTRY_VERIFY(enabled("readRomButton"));
        QVERIFY(!enabled("cancelButton"));
        QVERIFY2(logText().contains("no Mega Drive header"), "random data has no \"SEGA\" at 0x100");
    }

    // After Read ROM the log shows the cartridge header; a name typed without an extension gets .bin.
    void readRomLogsHeader()
    {
        QByteArray rom = randomBytes(0x80000, 7);
        rom.replace(0x100, 16, "SEGA GENESIS    ");
        rom.replace(0x150, 48, QByteArray("TEST GAME").leftJustified(48, ' '));
        rom.replace(0x1A0, 8, QByteArray::fromHex("000000000007FFFF"));
        rom[0x18E] = 0;
        rom[0x18F] = 0;
        m_fw->rom = rom;
        connectDevice();
        w<QComboBox>("romSizeCombo")->setCurrentIndex(0);
        m_nextSave = m_dir.filePath("noext");
        QTest::mouseClick(w<QPushButton>("readRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Cartridge header:"), 20000);
        QCOMPARE(readFile(m_dir.filePath("noext.bin")), rom);
        const QString log = logText();
        QVERIFY2(log.contains("Title: TEST GAME"), qPrintable(log));
        QVERIFY(log.contains("ROM size in the header: 512 KiB"));
        QVERIFY(!log.contains("truncated"));
    }

    void cancelReadLeavesNoFile()
    {
        m_fw->rom = randomBytes(0x80000, 2);
        m_fw->setFragmentation(200, 3);
        connectDevice();
        m_fw->holdAfterReplies = m_fwReplies() + 1 + 60;   // pause after 60 of 512 blocks
        m_nextSave = m_dir.filePath("cancelled.bin");
        QTest::mouseClick(w<QPushButton>("readRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(w<QProgressBar>("progressBar")->value() > 5, 10000);
        QTest::mouseClick(w<QPushButton>("cancelButton"), Qt::LeftButton);
        m_fw->resume();
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("incomplete file was not saved"), 20000);
        QVERIFY2(!QFileInfo::exists(m_nextSave), "a cancelled dump must not leave a file behind");
        // device still usable afterwards
        QTRY_VERIFY(enabled("detectButton"));
        QTest::mouseClick(w<QPushButton>("detectButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("MD FLASH CART"), 5000);
    }

    void sizeListOffers8MiBOnlyWithNewFirmware()
    {
        auto *combo = w<QComboBox>("romSizeCombo");
        QCOMPARE(combo->count(), 4);
        connectDevice();
        QCOMPARE(combo->count(), 4);                       // firmware 1.0: no FWVER line
        QTest::mouseClick(w<QPushButton>("connectButton"), Qt::LeftButton);   // disconnect
        QTRY_VERIFY_WITH_TIMEOUT(w<QPushButton>("connectButton")->text().remove('&') == "Connect", 5000);

        m_fw->fwVersion = "1.1.0-test";
        QTest::mouseClick(w<QPushButton>("connectButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(enabled("readRomButton"), 5000);   // the first connect left its text in the log
        QTRY_COMPARE_WITH_TIMEOUT(combo->count(), 5, 3000);
        QVERIFY(logText().contains("Firmware 1.1.0-test detected"));
        combo->setCurrentIndex(4);
        m_fw->rom = randomBytes(0x800000, 7);
        const QString out = m_dir.filePath("full.bin");
        m_nextSave = out;
        QTest::mouseClick(w<QPushButton>("readRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Read complete: 8388608 bytes"), 120000);
        QFile f(out);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.size(), qint64(0x800000));

        QTest::mouseClick(w<QPushButton>("connectButton"), Qt::LeftButton);   // disconnect
        QTRY_COMPARE_WITH_TIMEOUT(combo->count(), 4, 3000);   // the entry goes away with the connection
    }

    void writeRomChecksChipBeforeConfirmationAndDeclineDoesNotWrite()
    {
        connectDevice();
        const QString f = m_dir.filePath("game.bin");
        QVERIFY(writeFile(f, randomBytes(0x80000, 4)));
        m_nextOpen = f;
        m_confirmAnswer = false;
        const int before = m_fw->commands.size();
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QTRY_COMPARE_WITH_TIMEOUT(m_confirms.size(), 1, 5000);
        QCOMPARE(m_confirms.size(), 1);
        QVERIFY(m_confirms[0].second.contains("game.bin"));
        QVERIFY(m_confirms[0].second.contains("overwritten"));
        QVERIFY(m_confirms[0].second.contains("Pre-flash check"));
        QCOMPARE(m_fw->commands.size(), before + 1);
        QCOMPARE(static_cast<quint8>(m_fw->commands[before].at(0)), quint8(0x0D));
        QVERIFY(enabled("readRomButton"));
    }

    void writeRomAbove2MiBOnAKyStyleCartridgeWarnsBeforeConfirmation()
    {
        m_fw->flashId = "017E";
        m_fw->chipLine = "S29GL064N MD FLASH CART";
        connectDevice();
        const QString f = m_dir.filePath("large.bin");
        QVERIFY(writeFile(f, randomBytes(0x300000, 41)));   // 3 MiB
        m_nextOpen = f;
        m_confirmAnswer = false;
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QTRY_COMPARE_WITH_TIMEOUT(m_confirms.size(), 1, 5000);
        QVERIFY(m_confirms[0].second.contains("holds at most 2 MiB"));
        QVERIFY(m_confirms[0].second.contains("save RAM"));
        QVERIFY(enabled("readRomButton"));
    }

    void writeRomAtTheBoardLimitDoesNotWarn()
    {
        m_fw->flashId = "017E";
        m_fw->chipLine = "S29GL064N MD FLASH CART";
        connectDevice();
        const QString f = m_dir.filePath("limit.bin");
        QVERIFY(writeFile(f, randomBytes(0x200000, 42)));   // exactly 2 MiB
        m_nextOpen = f;
        m_confirmAnswer = false;
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QTRY_COMPARE_WITH_TIMEOUT(m_confirms.size(), 1, 5000);
        QVERIFY(!m_confirms[0].second.contains("holds at most"));
    }

    void writeRomEndToEnd()
    {
        m_fw->rom = QByteArray(0x80000, '\xFF');
        m_fw->setFragmentation(700, 9);
        connectDevice();
        const QByteArray image = randomBytes(0x80000, 5);
        const QString f = m_dir.filePath("game2.bin");
        QVERIFY(writeFile(f, image));
        m_nextOpen = f;
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Game written"), 30000);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Verified"), 30000);   // verify is on by default
        QCOMPARE(m_fw->rom, image);
        QVERIFY(m_fw->errors.isEmpty());
        QVERIFY(enabled("writeRomButton"));
    }

    void writeRomWithoutVerifyWhenUnchecked()
    {
        m_fw->rom = QByteArray(0x80000, '\xFF');
        connectDevice();
        w<QCheckBox>("verifyCheck")->setChecked(false);
        const QByteArray image = randomBytes(0x40000, 6);   // 256 KiB: not a size the old app accepted
        const QString f = m_dir.filePath("small.bin");
        QVERIFY(writeFile(f, image));
        m_nextOpen = f;
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Game written"), 30000);
        QTRY_VERIFY(enabled("writeRomButton"));
        QVERIFY(!logText().contains("Verif"));
        QCOMPARE(m_fw->rom.left(image.size()), image);
        QVERIFY(logText().contains("not a standard size"));
        for (const QByteArray &c : m_fw->commands)
            QVERIFY(static_cast<quint8>(c.at(0)) != 0x0A);
        w<QCheckBox>("verifyCheck")->setChecked(true);
    }

    void writeRomConvertsSmdFiles()
    {
        m_fw->rom = QByteArray(0x80000, '\xFF');
        connectDevice();
        QByteArray plain(0x8000, '\xFF');
        plain.replace(0x100, 16, "SEGA MEGA DRIVE ");
        for (int i = 0x200; i < plain.size(); ++i)
            plain[i] = static_cast<char>(i * 7 + 3);
        QByteArray smd(512, '\0');
        smd[8] = static_cast<char>(0xAA);
        smd[9] = static_cast<char>(0xBB);
        for (int b = 0; b < plain.size() / 16384; ++b) {
            QByteArray blk(16384, '\0');
            for (int i = 0; i < 8192; ++i) {
                blk[i] = plain.at(b * 16384 + 2 * i + 1);
                blk[8192 + i] = plain.at(b * 16384 + 2 * i);
            }
            smd += blk;
        }
        const QString f = m_dir.filePath("game.smd");
        QVERIFY(writeFile(f, smd));
        m_nextOpen = f;
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Verified"), 30000);
        QVERIFY(logText().contains("Super Magic Drive"));
        QCOMPARE(m_fw->rom.left(plain.size()), plain);
    }

    void writeRomWarnsAboutAHeaderButStillWrites()
    {
        m_fw->rom = QByteArray(0x80000, '\xFF');
        connectDevice();
        const QString f = m_dir.filePath("nothing.bin");
        QVERIFY(writeFile(f, randomBytes(0x10000, 8)));   // random data: no "SEGA"
        m_nextOpen = f;
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Game written"), 30000);
        QVERIFY(logText().contains("SEGA"));
        QTRY_COMPARE_WITH_TIMEOUT(m_confirms.size(), 1, 5000);
        QCOMPARE(m_confirms.size(), 1);
        QVERIFY(m_confirms[0].second.contains("SEGA"));   // the warning is in the confirmation too
    }

    void detectExplainsAChipTheFirmwareDoesNotKnow()
    {
        m_fw->flashId = "20DF";
        m_fw->chipLine = "NO FIND NGP CARD";
        connectDevice();
        QTest::mouseClick(w<QPushButton>("detectButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("M29W640DB"), 5000);
        QVERIFY(logText().contains("same commands"));
    }

    void detectNamesTheSpansionChipAndWarnsOnFirmware10()
    {
        m_fw->flashId = "17E";   // firmware 1.0 prints the two bytes without padding
        m_fw->chipLine = "NO FIND NGP CARD";
        connectDevice();
        QTest::mouseClick(w<QPushButton>("detectButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("S29GL064N"), 5000);
        QVERIFY(logText().contains("does not wait for the chip"));
        // The session holds the next command back for a moment after detect (firmware 1.0 drops bytes in that window);
        // the buttons come back with finished().
        QTRY_VERIFY_WITH_TIMEOUT(w<QPushButton>("writeRomButton")->isEnabled(), 5000);

        m_fw->rom = QByteArray(0x40000, '\xFF');
        const QString f = m_dir.filePath("s29.bin");
        QVERIFY(writeFile(f, randomBytes(0x40000, 11)));
        m_nextOpen = f;
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QTRY_COMPARE_WITH_TIMEOUT(m_confirms.size(), 1, 5000);
        QCOMPARE(m_confirms.size(), 1);
        QVERIFY(m_confirms[0].second.contains("does not wait for this chip"));
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Verified"), 30000);
    }

    void noWaitWarningWithTheNewFirmware()
    {
        m_fw->fwVersion = "1.1.0-test";
        m_fw->flashId = "017E";
        m_fw->chipLine = "S29GL064N MD FLASH CART";
        connectDevice();
        QTest::mouseClick(w<QPushButton>("detectButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("S29GL064N"), 5000);
        QVERIFY(!logText().contains("does not wait for the chip"));
    }

    void writeRomWithUnsupportedSizeIsRejectedBeforeAnything()
    {
        connectDevice();
        const QString f = m_dir.filePath("odd.bin");
        QVERIFY(writeFile(f, QByteArray(1235, 'x')));
        m_nextOpen = f;
        const int before = m_fw->commands.size();
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QVERIFY(logText().contains("odd number of bytes"));
        QVERIFY(m_confirms.isEmpty());
        QTest::qWait(50);
        QCOMPARE(m_fw->commands.size(), before);
    }

    void writeRomPreflightBlocksKnownCapacityMismatch()
    {
        m_fw->flashId = "8970";
        m_fw->chipLine = "NO FIND NGP CARD";
        connectDevice();
        const QString f = m_dir.filePath("too-large.bin");
        QVERIFY(writeFile(f, randomBytes(0x100000, 17)));
        m_nextOpen = f;
        const int before = m_fw->commands.size();
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("smaller than this ROM"), 5000);
        QVERIFY(m_confirms.isEmpty());
        QCOMPARE(m_fw->commands.size(), before + 1);
        QCOMPARE(static_cast<quint8>(m_fw->commands[before].at(0)), quint8(0x0D));
    }

    void writeRomPreflightBlocksUnsupportedFirmwareCommands()
    {
        m_fw->flashId = "C2F9";
        m_fw->chipLine = "NO FIND NGP CARD";
        connectDevice();
        const QString f = m_dir.filePath("needs-new-fw.bin");
        QVERIFY(writeFile(f, randomBytes(0x20000, 18)));
        m_nextOpen = f;
        const int before = m_fw->commands.size();
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("needs newer firmware commands"), 5000);
        QVERIFY(m_confirms.isEmpty());
        QCOMPARE(m_fw->commands.size(), before + 1);
        QCOMPARE(static_cast<quint8>(m_fw->commands[before].at(0)), quint8(0x0D));
    }

    void writeRomPreflightShowsUncertainChipBeforeUserDecision()
    {
        m_fw->flashId = "1234";
        m_fw->chipLine = "NO FIND NGP CARD";
        connectDevice();
        const QString f = m_dir.filePath("unknown-chip.bin");
        QVERIFY(writeFile(f, randomBytes(0x20000, 19)));
        m_nextOpen = f;
        m_confirmAnswer = false;
        const int before = m_fw->commands.size();
        QTest::mouseClick(w<QPushButton>("writeRomButton"), Qt::LeftButton);
        QTRY_COMPARE_WITH_TIMEOUT(m_confirms.size(), 1, 5000);
        QVERIFY(m_confirms[0].second.contains("Compatibility is uncertain"));
        QVERIFY(m_confirms[0].second.contains("ID 1234"));         // the ID, not the raw firmware line
        QVERIFY(!m_confirms[0].second.contains("FLASHID"));
        QCOMPARE(m_fw->commands.size(), before + 1);
        QCOMPARE(static_cast<quint8>(m_fw->commands[before].at(0)), quint8(0x0D));
    }

    void saveRoundTrip()
    {
        m_fw->sram = randomBytes(0x8000, 6);
        connectDevice();
        w<QComboBox>("saveSizeCombo")->setCurrentIndex(0);   // 32K
        m_nextSave = m_dir.filePath("save.srm");
        QTest::mouseClick(w<QPushButton>("readSaveButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Saved to"), 10000);
        QCOMPARE(readFile(m_nextSave), m_fw->sram);

        const QByteArray newSave = randomBytes(0x8000, 7);
        const QString f = m_dir.filePath("new.srm");
        QVERIFY(writeFile(f, newSave));
        m_nextOpen = f;
        QTest::mouseClick(w<QPushButton>("writeSaveButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Save written"), 10000);
        QCOMPARE(m_fw->sram, newSave);
    }

    void destructiveActionsAskAndHonourNo()
    {
        connectDevice();
        m_confirmAnswer = false;
        const int before = m_fw->commands.size();
        QTest::mouseClick(w<QPushButton>("eraseAllButton"), Qt::LeftButton);
        QTest::mouseClick(w<QPushButton>("eraseSizeButton"), Qt::LeftButton);
        QCOMPARE(m_confirms.size(), 2);
        QVERIFY(m_confirms[0].second.contains("lost"));
        QTest::qWait(100);
        QCOMPARE(m_fw->commands.size(), before);
    }

    void eraseBySizeShowsProgress()
    {
        connectDevice();
        QTest::mouseClick(w<QPushButton>("eraseSizeButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Erase complete"), 10000);
        QCOMPARE(w<QProgressBar>("progressBar")->value(), 100);
    }

    void eraseFailureIsShownAsError()
    {
        m_fw->eraseFails = true;
        connectDevice();
        QTest::mouseClick(w<QPushButton>("eraseAllButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("[error]"), 10000);
        QTRY_VERIFY(enabled("eraseAllButton"));
    }

    void unpluggingMidOperationRecovers()
    {
        m_fw->rom = randomBytes(0x80000, 8);
        m_fw->setFragmentation(100, 2);
        connectDevice();
        m_fw->holdAfterReplies = m_fwReplies() + 1 + 40;   // pause after 40 blocks, then the cable "breaks"
        m_nextSave = m_dir.filePath("unplug.bin");
        QTest::mouseClick(w<QPushButton>("readRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(w<QProgressBar>("progressBar")->value() > 3, 10000);
        ::close(m_master);   // the device disappears
        m_master = -1;
        delete m_notifier;
        m_notifier = nullptr;
        delete m_writeNotifier;
        m_writeNotifier = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("[error]"), 15000);
        QTRY_VERIFY_WITH_TIMEOUT(w<QPushButton>("connectButton")->text().remove('&') == "Connect", 5000);
        QVERIFY(!enabled("readRomButton"));
        QVERIFY2(!QFileInfo::exists(m_nextSave), "no partial file after the device vanished");
    }

    void compareFiles()
    {
        QByteArray a = randomBytes(300000, 10), b = a;
        for (int i = 0; i < 300; ++i)
            b[i * 7] = static_cast<char>(b[i * 7] ^ 0xFF);
        QVERIFY(writeFile(m_dir.filePath("a.bin"), a));
        QVERIFY(writeFile(m_dir.filePath("b.bin"), b));
        QVERIFY(writeFile(m_dir.filePath("c.bin"), a));
        // no device connected: comparison must work anyway
        m_openQueue = {m_dir.filePath("a.bin"), m_dir.filePath("b.bin")};
        QTest::mouseClick(w<QPushButton>("compareButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("300 difference"), 5000);
        QVERIFY(logText().contains("Only the first 20 differences are listed"));
        QCOMPARE(logText().count("differs"), 20);

        m_win->findChild<QPlainTextEdit *>("logView")->clear();
        m_openQueue = {m_dir.filePath("a.bin"), m_dir.filePath("c.bin")};
        QTest::mouseClick(w<QPushButton>("compareButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("identical"), 5000);
    }

    void layoutHasNoClippedControls_data()
    {
        QTest::addColumn<QSize>("size");
        QTest::newRow("minimum") << QSize(0, 0);   // 0 = the smallest size the window allows
        QTest::newRow("default") << QSize(460, 720);
        QTest::newRow("wide") << QSize(900, 800);
    }
    void layoutHasNoClippedControls()
    {
        QFETCH(QSize, size);
        m_win->resize(size.isEmpty() ? m_win->minimumSizeHint() : size);
        QTest::qWait(50);
        const auto buttons = m_win->findChildren<QPushButton *>();
        QVERIFY(buttons.size() >= 12);
        for (QPushButton *b : buttons) {
            QVERIFY2(b->width() >= b->sizeHint().width(), qPrintable(b->objectName() + " is clipped horizontally"));
            QVERIFY2(b->height() >= b->sizeHint().height(), qPrintable(b->objectName() + " is clipped vertically"));
        }
        for (QLabel *l : m_win->findChildren<QLabel *>()) {
            if (l->text().isEmpty()) continue;
            QVERIFY2(l->width() >= l->sizeHint().width(), qPrintable(l->text() + " is clipped"));
        }
        QVERIFY2(m_win->minimumSizeHint().width() <= 560 && m_win->minimumSizeHint().height() <= 700,
                 qPrintable(QStringLiteral("minimum size too large: %1x%2").arg(m_win->minimumSizeHint().width()).arg(m_win->minimumSizeHint().height())));
        // optional artefact for visual review
        const QString shots = qEnvironmentVariable("MD_SCREENSHOT_DIR");
        if (!shots.isEmpty()) {
            QDir().mkpath(shots);
            m_win->grab().save(QStringLiteral("%1/ui-%2x%3.png").arg(shots).arg(size.width()).arg(size.height()));
        }
    }

    void helpMenuHasGuideAndAbout()
    {
        const auto menus = m_win->menuBar()->actions();
        QCOMPARE(menus.size(), 1);
        QCOMPARE(menus[0]->text().remove('&'), QString("Help"));
        const auto items = menus[0]->menu()->actions();
        QStringList texts;
        for (auto *a : items)
            if (!a->isSeparator()) texts << a->text().remove('&');
        QCOMPARE(texts, (QStringList{"User guide", "About MD Rewriter"}));
    }

    void f1OpensTheGuideEvenWhileBusy()
    {
        m_fw->rom = randomBytes(0x80000, 12);
        m_fw->setFragmentation(100, 2);
        connectDevice();
        m_fw->holdAfterReplies = m_fwReplies() + 1 + 30;
        m_nextSave = m_dir.filePath("busy.bin");
        QTest::mouseClick(w<QPushButton>("readRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(!enabled("readRomButton"), 3000);
        QTest::qWait(200);
        QVERIFY(!enabled("readRomButton"));          // still busy: the device is paused
        QVERIFY(!m_win->findChild<HelpDialog *>("helpDialog"));
        QTest::keyClick(m_win, Qt::Key_F1);
        auto *h = m_win->findChild<HelpDialog *>("helpDialog");
        QVERIFY(h);
        QVERIFY(h->isVisible());
        QVERIFY(h->plainText().contains("Quick start"));
        // the operation keeps running while the guide is open
        m_fw->resume();
        QTRY_VERIFY_WITH_TIMEOUT(logText().contains("Saved to"), 30000);
        h->close();
    }

    void aboutBoxMentionsLicenseAndLinks()
    {
        QString shown;
        QTimer::singleShot(300, this, [&shown]() {
            for (QWidget *top : QApplication::topLevelWidgets()) {
                if (top->objectName() == "aboutBox") {
                    shown = static_cast<QMessageBox *>(top)->text();
                    top->close();
                }
            }
        });
        const auto items = m_win->menuBar()->actions()[0]->menu()->actions();
        items.last()->trigger();
        QVERIFY2(shown.contains("MD Rewriter"), qPrintable(shown));
        QVERIFY(shown.contains("MIT"));
        QVERIFY(shown.contains("github.com/legendaryredfox/md_rewriter"));
        QVERIFY(shown.contains("buymeacoffee.com/legendaryredfox"));
        QVERIFY(shown.contains("F1"));
    }

    void closeWhileBusyAsksFirst()
    {
        m_fw->rom = randomBytes(0x80000, 11);
        m_fw->setFragmentation(100, 2);
        connectDevice();
        m_fw->holdAfterReplies = m_fwReplies() + 1 + 30;
        m_nextSave = m_dir.filePath("x.bin");
        QTest::mouseClick(w<QPushButton>("readRomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(!enabled("readRomButton"), 3000);
        m_confirmAnswer = false;
        QVERIFY(!m_win->close());            // refused
        QVERIFY(m_win->isVisible());
        QCOMPARE(m_confirms.last().first, QString("Operation in progress"));
        m_confirmAnswer = true;
        QVERIFY(m_win->close());             // accepted
    }
};

QTEST_MAIN(TstE2E)
#include "tst_e2e.moc"
