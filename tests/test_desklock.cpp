#include "core/ConfigStore.h"
#include "core/DesktopBackend.h"
#include "core/DesktopService.h"
#include "core/DisplayMonitor.h"
#include "core/HotkeyManager.h"
#include "core/LayoutPlacement.h"
#include "ui/GlassStyle.h"
#include "ui/LayoutMinimapWidget.h"
#include "ui/MainWindow.h"
#include "ui/OnboardingDialog.h"
#include "ui/SettingsDialog.h"

#include <QApplication>
#include <QDir>
#include <QPushButton>
#include <QTemporaryDir>
#include <QtTest>

using namespace desklock;

namespace {

class MockDesktopBackend : public IDesktopBackend {
public:
    QVector<DesktopIconItem> icons;
    bool autoArrange = false;
    bool failList = false;
    bool failApply = false;

    QString backendName() const override { return QStringLiteral("MockBackend"); }

    bool listIcons(QVector<DesktopIconItem>& outIcons, QString& outError) override {
        if (failList) {
            outError = QStringLiteral("mock list error");
            return false;
        }
        outIcons = icons;
        return true;
    }

    bool applyPositions(const QHash<QString, QPoint>& targetPositions,
                        int& outMovedCount,
                        QString& outError) override {
        if (failApply) {
            outError = QStringLiteral("mock apply error");
            return false;
        }
        outMovedCount = 0;
        for (auto& ic : icons) {
            auto it = targetPositions.constFind(ic.id);
            if (it != targetPositions.constEnd()) {
                ic.pos = it.value();
                ++outMovedCount;
            }
        }
        return true;
    }

    bool isAutoArrangeEnabled(bool& outEnabled, QString&) override {
        outEnabled = autoArrange;
        return true;
    }

    bool setAutoArrangeEnabled(bool enabled, QString&) override {
        autoArrange = enabled;
        return true;
    }
};

}  // namespace

class DeskLockTests : public QObject {
    Q_OBJECT

private slots:
    void testDisplayFingerprintStableAndPrimaryFirst() {
        MonitorSnapshot sec;
        sec.deviceName = QStringLiteral("\\\\.\\DISPLAY6");
        sec.monitorRect = QRect(3840, 0, 1920, 1080);
        sec.workRect = QRect(3840, 0, 1920, 1032);
        sec.dpi = 96;
        sec.primary = false;

        MonitorSnapshot pri;
        pri.deviceName = QStringLiteral("\\\\.\\DISPLAY1");
        pri.monitorRect = QRect(0, 0, 3840, 2160);
        pri.workRect = QRect(0, 0, 3840, 2088);
        pri.dpi = 144;
        pri.primary = true;

        const DisplayTopology t1 = buildDisplayTopology({sec, pri});
        const DisplayTopology t2 = buildDisplayTopology({pri, sec});

        QCOMPARE(t1.fingerprint, QStringLiteral("P_3840x2160@144__S_1920x1080@96"));
        QCOMPARE(t1.fingerprint, t2.fingerprint);
        QCOMPARE(t1.readableLabel, QStringLiteral("3840×2160 (150%) + 1920×1080 (100%)"));
        QCOMPARE(t1.primaryWidth, 3840);
        QCOMPARE(t1.primaryDpi, 144);
    }

    void testLayoutPlacementRestoreAndAvoidOverlap() {
        LayoutProfile saved;
        saved.fingerprint = QStringLiteral("P_1920x1080@96");
        saved.primaryWidth = 1920;
        saved.primaryHeight = 1080;
        saved.primaryDpi = 96;
        saved.icons = {
            {QStringLiteral("C:\\Desktop\\Work"), QStringLiteral("Work"), true, QPoint(24, 24)},
            {QStringLiteral("C:\\Desktop\\Notes.txt"), QStringLiteral("Notes.txt"), false, QPoint(24, 130)}
        };

        // 模拟：原有图标被挤乱，且桌面多了一个新文件，其当前坐标刚好压在 (24, 24) 上
        QVector<DesktopIconItem> current = {
            {QStringLiteral("C:\\Desktop\\Work"), QStringLiteral("Work"), true, QPoint(500, 500)},
            {QStringLiteral("C:\\Desktop\\Notes.txt"), QStringLiteral("Notes.txt"), false, QPoint(600, 500)},
            {QStringLiteral("C:\\Desktop\\NewFile.zip"), QStringLiteral("NewFile.zip"), false, QPoint(24, 24)}
        };

        const QRect workRect(0, 0, 1920, 1032);
        const PlacementPlan avoidPlan = computeLayoutPlacement(saved, current, workRect, 96, NewIconPolicy::AvoidOverlap);
        QCOMPARE(avoidPlan.restoredCount, 2);
        QCOMPARE(avoidPlan.placedNewCount, 1);
        QCOMPARE(avoidPlan.targetPositions.value(QStringLiteral("C:\\Desktop\\Work")), QPoint(24, 24));
        QCOMPARE(avoidPlan.targetPositions.value(QStringLiteral("C:\\Desktop\\Notes.txt")), QPoint(24, 130));
        const QPoint newPos = avoidPlan.targetPositions.value(QStringLiteral("C:\\Desktop\\NewFile.zip"));
        QVERIFY(newPos != QPoint(24, 24));
        QVERIFY(newPos != QPoint(24, 130));
        QVERIFY(workRect.contains(newPos));

        const PlacementPlan keepPlan = computeLayoutPlacement(saved, current, workRect, 96, NewIconPolicy::KeepCurrent);
        QCOMPARE(keepPlan.skippedCount, 1);
        QCOMPARE(keepPlan.targetPositions.value(QStringLiteral("C:\\Desktop\\NewFile.zip")), QPoint(24, 24));
    }

    void testConfigStoreCacheAndAtomicPersistence() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/desklock_test_XXXXXX"));
        QVERIFY(dir.isValid());
        const QString cfgPath = dir.filePath(QStringLiteral("config.json"));
        const QString exportPath = dir.filePath(QStringLiteral("export.json"));

        QString err;
        {
            ConfigStore store(cfgPath);
            AppSettings s = store.settings();
            s.debounceMs = 2500;
            s.onboardingCompleted = true;
            s.hotkeys.saveLayout = QStringLiteral("Ctrl+Shift+S");
            QVERIFY(store.updateSettings(s, err));

            LayoutProfile p;
            p.fingerprint = QStringLiteral("P_3840x2160@144");
            p.alias = QStringLiteral("4K 单屏");
            p.readableLabel = QStringLiteral("3840×2160 (150%)");
            p.primaryWidth = 3840;
            p.primaryHeight = 2160;
            p.primaryDpi = 144;
            p.icons = {{QStringLiteral("id1"), QStringLiteral("Projects"), true, QPoint(40, 40)}};
            QVERIFY(store.upsertProfile(p, err));
            QVERIFY(store.exportToFile(exportPath, err));
        }

        ConfigStore reloaded(cfgPath);
        QCOMPARE(reloaded.settings().debounceMs, 2500);
        QCOMPARE(reloaded.settings().onboardingCompleted, true);
        QCOMPARE(reloaded.settings().hotkeys.saveLayout, QStringLiteral("Ctrl+Shift+S"));
        QCOMPARE(reloaded.profiles().size(), 1);
        QCOMPARE(reloaded.profiles().first().alias, QStringLiteral("4K 单屏"));

        int imported = 0;
        ConfigStore cleanStore(dir.filePath(QStringLiteral("clean.json")));
        QVERIFY(cleanStore.importFromFile(exportPath, imported, err));
        QCOMPARE(imported, 1);
        QCOMPARE(cleanStore.profiles().size(), 1);
    }

    void testDesktopServiceSaveRestoreUndoAndAutoArrange() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/desklock_svc_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("svc.json")));

        auto mock = std::make_shared<MockDesktopBackend>();
        mock->icons = {
            {QStringLiteral("f1"), QStringLiteral("Code"), true, QPoint(30, 30)},
            {QStringLiteral("f2"), QStringLiteral("Docs"), true, QPoint(30, 140)}
        };
        mock->autoArrange = true;

        DesktopService svc(store, mock, nullptr);
        bool aa = false;
        QString err;
        QVERIFY(svc.isAutoArrangeEnabled(aa, err));
        QVERIFY(aa);
        QVERIFY(svc.disableAutoArrange(err));
        QVERIFY(svc.isAutoArrangeEnabled(aa, err));
        QVERIFY(!aa);

        MonitorSnapshot mon;
        mon.monitorRect = QRect(0, 0, 1920, 1080);
        mon.workRect = QRect(0, 0, 1920, 1032);
        mon.dpi = 96;
        mon.primary = true;
        const DisplayTopology topo = buildDisplayTopology({mon});

        LayoutProfile saved;
        QVERIFY(svc.saveCurrentLayout(topo, QStringLiteral("办公"), saved, err));

        // 模拟切屏后桌面图标被 Windows 挤乱
        mock->icons[0].pos = QPoint(800, 600);
        mock->icons[1].pos = QPoint(900, 600);

        const RestoreResult res = svc.restoreLayout(topo.fingerprint, topo);
        QVERIFY(res.success);
        QCOMPARE(res.restoredCount, 2);
        QCOMPARE(mock->icons[0].pos, QPoint(30, 30));
        QCOMPARE(mock->icons[1].pos, QPoint(30, 140));
        // 验证自动恢复不会覆写已保存配置
        QCOMPARE(store.profileByFingerprint(topo.fingerprint)->icons[0].pos, QPoint(30, 30));

        // 撤销恢复
        QVERIFY(svc.canUndoLastRestore());
        const RestoreResult undoRes = svc.undoLastRestore();
        QVERIFY(undoRes.success);
        QCOMPARE(mock->icons[0].pos, QPoint(800, 600));
        QVERIFY(!svc.canUndoLastRestore());
    }

    void testHotkeyParsingAndConflictDetection() {
        const ParsedHotkey p = HotkeyManager::parseHotkeyString(QStringLiteral("ctrl + alt + s"));
        QVERIFY(p.valid);
        QCOMPARE(p.normalized, QStringLiteral("Ctrl+Alt+S"));

        const ParsedHotkey bad = HotkeyManager::parseHotkeyString(QStringLiteral("S"));
        QVERIFY(!bad.valid);

        HotkeyBindings b;
        b.saveLayout = QStringLiteral("Ctrl+Alt+S");
        b.restoreLayout = QStringLiteral("ctrl+alt+s");
        b.toggleWindow = QStringLiteral("Ctrl+Alt+D");
        const QStringList conflicts = HotkeyManager::detectDuplicateConflicts(b);
        QCOMPARE(conflicts.size(), 1);
    }

    void testOffscreenUiSmoke() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/desklock_ui_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("ui.json")));
        auto mock = std::make_shared<MockDesktopBackend>();
        mock->icons = {{QStringLiteral("a"), QStringLiteral("FolderA"), true, QPoint(40, 40)}};
        DesktopService svc(store, mock, nullptr);
        DisplayMonitor monitor(1500);
        HotkeyManager hotkeys;

        desklock::ui::applyGlobalLightStyle(*qApp);

        desklock::ui::MainWindow win(store, svc, monitor, hotkeys);
        win.resize(980, 640);
        QVERIFY(!win.grab().isNull());

        desklock::ui::OnboardingDialog onb(store.settings().hotkeys);
        QVERIFY(!onb.grab().isNull());

        desklock::ui::SettingsDialog dlg(store.settings(), false);
        QVERIFY(!dlg.hasPendingChanges());
        auto* applyBtn = dlg.findChild<QPushButton*>(QStringLiteral("PrimaryBtn"));
        QVERIFY(applyBtn != nullptr);
        QVERIFY(!applyBtn->isEnabled());
        QVERIFY(!dlg.grab().isNull());
    }
};

QTEST_MAIN(DeskLockTests)
#include "test_desklock.moc"
