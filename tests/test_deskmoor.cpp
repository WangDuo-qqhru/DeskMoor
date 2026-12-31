#include "core/ConfigStore.h"
#include "core/DesktopBackend.h"
#include "core/DesktopChangeWatcher.h"
#include "core/DesktopService.h"
#include "core/DisplayMonitor.h"
#include "core/GuardianController.h"
#include "core/HotkeyManager.h"
#include "core/LayoutPlacement.h"
#include "ui/GlassStyle.h"
#include "ui/LayoutMinimapWidget.h"
#include "ui/MainWindow.h"
#include "ui/OnboardingDialog.h"
#include "ui/SettingsDialog.h"

#include <QApplication>
#include <QDir>
#include <QListWidget>
#include <QPushButton>
#include <QTemporaryDir>
#include <QtTest>

using namespace deskmoor;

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

class DeskMoorTests : public QObject {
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
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_test_XXXXXX"));
        QVERIFY(dir.isValid());
        const QString cfgPath = dir.filePath(QStringLiteral("config.json"));
        const QString exportPath = dir.filePath(QStringLiteral("export.json"));

        QString err;
        {
            ConfigStore store(cfgPath);
            AppSettings s = store.settings();
            s.debounceMs = 2500;
            s.autoSaveOnNewDisplay = false;
            s.autoSaveOnDesktopChange = true;
            s.autoSaveDebounceSec = 10;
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
        QCOMPARE(reloaded.settings().autoSaveOnNewDisplay, false);
        QCOMPARE(reloaded.settings().autoSaveOnDesktopChange, true);
        QCOMPARE(reloaded.settings().autoSaveDebounceSec, 10);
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
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_svc_XXXXXX"));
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

    void testLayoutDiffToleranceAndAutoSaveOutcomes() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_autosave_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("autosave.json")));

        auto mock = std::make_shared<MockDesktopBackend>();
        mock->icons = {
            {QStringLiteral("a"), QStringLiteral("FolderA"), true, QPoint(40, 40)},
            {QStringLiteral("b"), QStringLiteral("FileB"), false, QPoint(40, 140)}
        };
        DesktopService svc(store, mock, nullptr);

        MonitorSnapshot mon;
        mon.monitorRect = QRect(0, 0, 2560, 1440);
        mon.workRect = QRect(0, 0, 2560, 1392);
        mon.dpi = 96;
        mon.primary = true;
        const DisplayTopology topo = buildDisplayTopology({mon});

        // 1. 开启自动排列时拒绝自动保存
        mock->autoArrange = true;
        LayoutProfile saved;
        QString err;
        QCOMPARE(svc.tryAutoSaveIfChanged(topo, true, true, saved, err), AutoSaveOutcome::BlockedByAutoArrange);

        // 2. 新分辨率首次自动保存
        mock->autoArrange = false;
        QCOMPARE(svc.tryAutoSaveIfChanged(topo, true, false, saved, err), AutoSaveOutcome::SavedNewProfile);
        QCOMPARE(saved.icons.size(), 2);

        // 3. ±2px 微小抖动不触发重复保存
        mock->icons[0].pos = QPoint(42, 41);
        QCOMPARE(svc.tryAutoSaveIfChanged(topo, false, true, saved, err), AutoSaveOutcome::NotNeeded);

        // 4. 明显移动或新增图标触发自动更新
        mock->icons[0].pos = QPoint(220, 220);
        QCOMPARE(svc.tryAutoSaveIfChanged(topo, false, true, saved, err), AutoSaveOutcome::UpdatedExisting);
        QCOMPARE(store.profileByFingerprint(topo.fingerprint)->icons[0].pos, QPoint(220, 220));

        // 5. 切屏保护窗逻辑验证
        DesktopChangeWatcher watcher(6, false);
        QVERIFY(!watcher.isGuarded());
        watcher.pauseForGuard(3000);
        QVERIFY(watcher.isGuarded());
    }

    void testGuardianControllerHeadlessAutoRestoreAndAutoSave() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_guard_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("guard.json")));

        auto mock = std::make_shared<MockDesktopBackend>();
        mock->icons = {{QStringLiteral("x1"), QStringLiteral("Work"), true, QPoint(50, 50)}};
        DesktopService svc(store, mock, nullptr);
        DisplayMonitor monitor(1500);
        DesktopChangeWatcher watcher(6, false);
        HotkeyManager hotkeys;

        GuardianController guardian(store, svc, monitor, watcher, hotkeys);

        // 1. 切到新分辨率 -> 进入 15s 稳定确认期，不立即覆写或建档，且保护窗激活
        MonitorSnapshot mNew;
        mNew.monitorRect = QRect(0, 0, 1920, 1080);
        mNew.workRect = QRect(0, 0, 1920, 1032);
        mNew.dpi = 96;
        mNew.primary = true;
        const DisplayTopology tNew = buildDisplayTopology({mNew});

        guardian.onTopologySettled(tNew);
        QVERIFY(!store.profileByFingerprint(tNew.fingerprint).has_value());
        QVERIFY(watcher.isGuarded());

        // 2. 切回已存在布局的屏幕 -> 自动恢复，不覆写旧布局
        MonitorSnapshot mSaved;
        mSaved.monitorRect = QRect(0, 0, 3840, 2160);
        mSaved.workRect = QRect(0, 0, 3840, 2088);
        mSaved.dpi = 144;
        mSaved.primary = true;
        const DisplayTopology tSaved = buildDisplayTopology({mSaved});

        LayoutProfile savedProfile;
        savedProfile.fingerprint = tSaved.fingerprint;
        savedProfile.alias = QStringLiteral("4K 办公");
        savedProfile.readableLabel = tSaved.readableLabel;
        savedProfile.primaryWidth = 3840;
        savedProfile.primaryHeight = 2160;
        savedProfile.primaryDpi = 144;
        savedProfile.workRect = tSaved.primaryWorkRect;
        savedProfile.icons = {{QStringLiteral("x1"), QStringLiteral("Work"), true, QPoint(120, 120)}};
        QString err;
        QVERIFY(store.upsertProfile(savedProfile, err));

        mock->icons[0].pos = QPoint(800, 800);
        guardian.onTopologySettled(tSaved);
        QCOMPARE(mock->icons[0].pos, QPoint(120, 120));
        QVERIFY(svc.canUndoLastRestore());

        // 3. 撤销恢复
        guardian.undoLastRestore();
        QCOMPARE(mock->icons[0].pos, QPoint(800, 800));
    }

    void testCutScreenRaceNeverOverwritesTargetProfile() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_race_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("race.json")));

        auto mock = std::make_shared<MockDesktopBackend>();
        DesktopService svc(store, mock, nullptr);
        DisplayMonitor monitor(600);
        DesktopChangeWatcher watcher(6, false);
        HotkeyManager hotkeys;

        MonitorSnapshot monLaptop;
        monLaptop.monitorRect = QRect(0, 0, 1920, 1080);
        monLaptop.workRect = QRect(0, 0, 1920, 1032);
        monLaptop.dpi = 96;
        monLaptop.primary = true;
        const DisplayTopology tLaptop = buildDisplayTopology({monLaptop});

        MonitorSnapshot mon4K;
        mon4K.monitorRect = QRect(0, 0, 3840, 2160);
        mon4K.workRect = QRect(0, 0, 3840, 2088);
        mon4K.dpi = 144;
        mon4K.primary = true;
        const DisplayTopology t4K = buildDisplayTopology({mon4K});

        LayoutProfile pLaptop;
        pLaptop.fingerprint = tLaptop.fingerprint;
        pLaptop.alias = QStringLiteral("笔记本");
        pLaptop.readableLabel = tLaptop.readableLabel;
        pLaptop.primaryWidth = 1920;
        pLaptop.primaryHeight = 1080;
        pLaptop.primaryDpi = 96;
        pLaptop.workRect = tLaptop.primaryWorkRect;
        pLaptop.icons = {{QStringLiteral("f1"), QStringLiteral("App"), false, QPoint(20, 20)}};

        LayoutProfile p4K;
        p4K.fingerprint = t4K.fingerprint;
        p4K.alias = QStringLiteral("外接 4K");
        p4K.readableLabel = t4K.readableLabel;
        p4K.primaryWidth = 3840;
        p4K.primaryHeight = 2160;
        p4K.primaryDpi = 144;
        p4K.workRect = t4K.primaryWorkRect;
        p4K.icons = {{QStringLiteral("f1"), QStringLiteral("App"), false, QPoint(500, 300)}};

        QString err;
        QVERIFY(store.upsertProfile(pLaptop, err));
        QVERIFY(store.upsertProfile(p4K, err));

        DisplayTopology currentMockTopo = tLaptop;
        GuardianController guardian(store, svc, monitor, watcher, hotkeys);
        guardian.setTopologyProviderForTest([&]() { return currentMockTopo; });
        guardian.onTopologySettled(tLaptop);
        watcher.clearGuardForTest(); // 模拟已稳定使用超过 15 秒保护窗

        // 模拟：刚从笔记本切到外接 4K，桌面图标被系统挤乱到了 (10, 10)，
        // 且假定 onDesktopChangeSettled 在 onTopologySettled 之前抢先触发
        currentMockTopo = t4K;
        mock->icons = {{QStringLiteral("f1"), QStringLiteral("App"), false, QPoint(10, 10)}};
        guardian.onDesktopChangeSettled();

        // 断言：4K 的配置 (500, 300) 绝未被 (10, 10) 覆盖，且直接把桌面恢复回 (500, 300)！
        QCOMPARE(store.profileByFingerprint(t4K.fingerprint)->icons[0].pos, QPoint(500, 300));
        QCOMPARE(mock->icons[0].pos, QPoint(500, 300));
    }

    void testTransitionLockAndPreviousBackupRollback() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_rb_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("rb.json")));

        auto mock = std::make_shared<MockDesktopBackend>();
        mock->icons = {{QStringLiteral("f1"), QStringLiteral("Docs"), true, QPoint(40, 40)}};
        DesktopService svc(store, mock, nullptr);
        DisplayMonitor monitor(600);
        DesktopChangeWatcher watcher(6, false);
        HotkeyManager hotkeys;

        MonitorSnapshot mon;
        mon.monitorRect = QRect(0, 0, 2560, 1440);
        mon.workRect = QRect(0, 0, 2560, 1392);
        mon.dpi = 96;
        mon.primary = true;
        const DisplayTopology topo = buildDisplayTopology({mon});

        GuardianController guardian(store, svc, monitor, watcher, hotkeys);
        guardian.setTopologyProviderForTest([&]() { return topo; });

        guardian.saveCurrentLayout();
        QCOMPARE(store.profileByFingerprint(topo.fingerprint)->icons[0].pos, QPoint(40, 40));

        // 切屏过渡锁开启时，即使触发桌面变动也绝不保存
        guardian.onDisplayChangeStarted();
        QVERIFY(guardian.isTransitionLocked());
        mock->icons[0].pos = QPoint(999, 999);
        guardian.onDesktopChangeSettled();
        QCOMPARE(store.profileByFingerprint(topo.fingerprint)->icons[0].pos, QPoint(40, 40));

        // 解除过渡并重新保存新版 (300, 300)，检查 previousIcons 保留了 (40, 40)
        guardian.saveCurrentLayout();
        const auto updated = store.profileByFingerprint(topo.fingerprint);
        QVERIFY(updated.has_value());
        QVERIFY(updated->hasPreviousBackup());
        QCOMPARE(updated->icons[0].pos, QPoint(999, 999));
        QCOMPARE(updated->previousIcons[0].pos, QPoint(40, 40));

        // 一键回退上一版保存，应还原到 (40, 40) 并应用到桌面
        guardian.rollbackSelectedProfile(topo.fingerprint);
        QCOMPARE(store.profileByFingerprint(topo.fingerprint)->icons[0].pos, QPoint(40, 40));
        QCOMPARE(mock->icons[0].pos, QPoint(40, 40));
    }

    void testMassShuffleCircuitBreakerBlocksAutoSave() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_cb_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("cb.json")));

        auto mock = std::make_shared<MockDesktopBackend>();
        for (int i = 0; i < 10; ++i) {
            mock->icons.append({QStringLiteral("id_%1").arg(i), QStringLiteral("Item%1").arg(i), false, QPoint(40, 40 + i * 90)});
        }
        DesktopService svc(store, mock, nullptr);

        MonitorSnapshot mon;
        mon.monitorRect = QRect(0, 0, 1920, 1080);
        mon.workRect = QRect(0, 0, 1920, 1032);
        mon.dpi = 96;
        mon.primary = true;
        const DisplayTopology topo = buildDisplayTopology({mon});

        LayoutProfile saved;
        QString err;
        QVERIFY(svc.saveCurrentLayout(topo, QStringLiteral("办公默认"), saved, err));

        // 1. 模拟异常大面积乱排：10 个图标中有 6 个大幅移位 (60%) -> 必须熔断！
        for (int i = 0; i < 6; ++i) {
            mock->icons[i].pos = QPoint(900 + i * 40, 500);
        }
        QCOMPARE(svc.tryAutoSaveIfChanged(topo, false, true, saved, err), AutoSaveOutcome::BlockedByMassChange);
        QCOMPARE(store.defaultProfileByFingerprint(topo.fingerprint)->icons[0].pos, QPoint(40, 40));

        // 2. 还原后模拟正常小幅调整：仅移动 2 个图标 (20%) -> 允许自动更新
        for (int i = 0; i < 6; ++i) {
            mock->icons[i].pos = QPoint(40, 40 + i * 90);
        }
        mock->icons[0].pos = QPoint(140, 40);
        mock->icons[1].pos = QPoint(140, 130);
        QCOMPARE(svc.tryAutoSaveIfChanged(topo, false, true, saved, err), AutoSaveOutcome::UpdatedExisting);
        QCOMPARE(store.defaultProfileByFingerprint(topo.fingerprint)->icons[0].pos, QPoint(140, 40));
    }

    void testCustomImportedProfilesStayIndependentFromDefaults() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_custom_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("main.json")));
        ConfigStore otherStore(dir.filePath(QStringLiteral("other.json")));

        MonitorSnapshot mon;
        mon.monitorRect = QRect(0, 0, 1920, 1080);
        mon.workRect = QRect(0, 0, 1920, 1032);
        mon.dpi = 96;
        mon.primary = true;
        const DisplayTopology topo = buildDisplayTopology({mon});

        auto mock = std::make_shared<MockDesktopBackend>();
        mock->icons = {{QStringLiteral("f1"), QStringLiteral("Work"), true, QPoint(50, 50)}};
        DesktopService svc(store, mock, nullptr);

        // 先保存本机屏幕默认配置
        LayoutProfile defSaved;
        QString err;
        QVERIFY(svc.saveCurrentLayout(topo, QStringLiteral("默认办公"), defSaved, err));

        // 准备另一份同分辨率的导入 JSON（图标在 600, 600）
        LayoutProfile importedSrc;
        importedSrc.fingerprint = topo.fingerprint;
        importedSrc.alias = QStringLiteral("演示专用布局超长名称测试不截断");
        importedSrc.readableLabel = topo.readableLabel;
        importedSrc.primaryWidth = 1920;
        importedSrc.primaryHeight = 1080;
        importedSrc.primaryDpi = 96;
        importedSrc.workRect = topo.primaryWorkRect;
        importedSrc.icons = {{QStringLiteral("f1"), QStringLiteral("Work"), true, QPoint(600, 600)}};
        QVERIFY(otherStore.upsertProfile(importedSrc, err));
        const QString exportPath = dir.filePath(QStringLiteral("shared.json"));
        QVERIFY(otherStore.exportToFile(exportPath, err));

        // 导入后：应作为独立自定义配置存在，不与默认配置重合（总数=2）
        int importedCount = 0;
        QVERIFY(store.importFromFile(exportPath, importedCount, err));
        QCOMPARE(importedCount, 1);
        QCOMPARE(store.profiles().size(), 2);

        QString customId;
        for (const auto& p : store.profiles()) {
            if (p.isCustom) {
                customId = p.effectiveId();
            }
        }
        QVERIFY(!customId.isEmpty());
        QVERIFY(customId.startsWith(QStringLiteral("custom::")));

        // 重命名自定义配置不影响默认配置
        QVERIFY(store.renameProfile(customId, QStringLiteral("我的独立自定义布局"), err));
        QCOMPARE(store.defaultProfileByFingerprint(topo.fingerprint)->alias, QStringLiteral("默认办公"));
        QCOMPARE(store.profileById(customId)->alias, QStringLiteral("我的独立自定义布局"));

        // 自动保存仅更新默认配置，绝不触碰自定义配置
        mock->icons[0].pos = QPoint(88, 88);
        LayoutProfile autoSaved;
        QCOMPARE(svc.tryAutoSaveIfChanged(topo, false, true, autoSaved, err), AutoSaveOutcome::UpdatedExisting);
        QCOMPARE(store.defaultProfileByFingerprint(topo.fingerprint)->icons[0].pos, QPoint(88, 88));
        QCOMPARE(store.profileById(customId)->icons[0].pos, QPoint(600, 600));

        // 用户可以自由切换到该自定义配置
        const RestoreResult res = svc.restoreLayout(customId, topo);
        QVERIFY(res.success);
        QCOMPARE(mock->icons[0].pos, QPoint(600, 600));
    }

    void testNonDisplayDeviceEventUnlocksTransitionLock() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_unlock_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("unlock.json")));
        auto mock = std::make_shared<MockDesktopBackend>();
        DesktopService svc(store, mock, nullptr);
        DisplayMonitor monitor(600);
        DesktopChangeWatcher watcher(6, false);
        HotkeyManager hotkeys;

        GuardianController guardian(store, svc, monitor, watcher, hotkeys);
        guardian.onDisplayChangeStarted();
        QVERIFY(guardian.isTransitionLocked());

        // 模拟插拔 U 盘等未引起屏幕指纹变化的事件结束，必须解除过渡锁
        guardian.onDisplayTransitionCancelled();
        QVERIFY(!guardian.isTransitionLocked());
    }

    void testStressLoopNoCrashAndWindowLifecycle() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_stress_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("stress.json")));

        auto mock = std::make_shared<MockDesktopBackend>();
        for (int i = 0; i < 20; ++i) {
            mock->icons.append({QStringLiteral("s_%1").arg(i), QStringLiteral("Item%1").arg(i), i % 2 == 0, QPoint(40 + (i % 5) * 100, 40 + (i / 5) * 100)});
        }
        DesktopService svc(store, mock, nullptr);
        DisplayMonitor monitor(600);
        DesktopChangeWatcher watcher(6, false);
        HotkeyManager hotkeys;

        MonitorSnapshot monA;
        monA.monitorRect = QRect(0, 0, 1920, 1080);
        monA.workRect = QRect(0, 0, 1920, 1032);
        monA.dpi = 96;
        monA.primary = true;
        const DisplayTopology tA = buildDisplayTopology({monA});

        MonitorSnapshot monB;
        monB.monitorRect = QRect(0, 0, 3840, 2160);
        monB.workRect = QRect(0, 0, 3840, 2088);
        monB.dpi = 144;
        monB.primary = true;
        const DisplayTopology tB = buildDisplayTopology({monB});

        QString err;
        LayoutProfile pA, pB;
        DisplayTopology active = tA;
        GuardianController guardian(store, svc, monitor, watcher, hotkeys);
        guardian.setTopologyProviderForTest([&]() { return active; });
        guardian.setMinStableMsForTest(0);

        QVERIFY(svc.saveCurrentLayout(tA, QStringLiteral("屏A"), pA, err));
        QVERIFY(svc.saveCurrentLayout(tB, QStringLiteral("屏B"), pB, err));

        // 300 次高频切屏恢复循环
        for (int iter = 0; iter < 300; ++iter) {
            const DisplayTopology& target = (iter % 2 == 0) ? tA : tB;
            active = target;
            mock->icons[0].pos = QPoint(999, 999);
            guardian.onDisplayChangeStarted();
            guardian.onTopologySettled(target);
            QCOMPARE(mock->icons[0].pos, QPoint(40, 40));
        }

        // 100 次大面积乱排熔断 + 100 次小幅变动更新
        active = tA;
        for (int iter = 0; iter < 100; ++iter) {
            for (int k = 0; k < 12; ++k) {
                mock->icons[k].pos = QPoint(1200 + k * 20, 800);
            }
            LayoutProfile out;
            QCOMPARE(svc.tryAutoSaveIfChanged(tA, false, true, out, err), AutoSaveOutcome::BlockedByMassChange);

            for (int k = 0; k < 12; ++k) {
                mock->icons[k].pos = QPoint(40 + (k % 5) * 100, 40 + (k / 5) * 100);
            }
            mock->icons[0].pos = QPoint(50 + iter * 5, 40);
            QCOMPARE(svc.tryAutoSaveIfChanged(tA, false, true, out, err), AutoSaveOutcome::UpdatedExisting);
        }

        // 30 次主窗口反复创建、离屏渲染、关闭销毁生命周期压力测试
        deskmoor::ui::applyGlobalLightStyle(*qApp);
        for (int w = 0; w < 30; ++w) {
            auto* win = new deskmoor::ui::MainWindow(store, svc, monitor, guardian);
            win->resize(1040, 660);
            QVERIFY(!win->grab().isNull());
            delete win;
        }
    }

    void testMultiMonitorPreservesSecondaryIconsAndCrossUserNameMatch() {
        LayoutProfile saved;
        saved.fingerprint = QStringLiteral("P_3840x2160@144__S_1920x1080@96");
        saved.primaryWidth = 3840;
        saved.primaryHeight = 2160;
        saved.primaryDpi = 144;
        saved.icons = {
            {QStringLiteral("C:\\Users\\Alice\\Desktop\\Primary.txt"), QStringLiteral("Primary.txt"), false, QPoint(40, 40)},
            {QStringLiteral("C:\\Users\\Alice\\Desktop\\RightSec.txt"), QStringLiteral("RightSec.txt"), false, QPoint(4100, 120)},
            {QStringLiteral("C:\\Users\\Alice\\Desktop\\LeftSec.txt"), QStringLiteral("LeftSec.txt"), false, QPoint(-800, 120)}
        };

        // 模拟在另一台电脑/账户下（Bob 路径不同，但图标名称一致）且处于三屏扩展模式（含左副屏和右副屏）
        QVector<DesktopIconItem> current = {
            {QStringLiteral("C:\\Users\\Bob\\Desktop\\Primary.txt"), QStringLiteral("Primary.txt"), false, QPoint(0, 0)},
            {QStringLiteral("C:\\Users\\Bob\\Desktop\\RightSec.txt"), QStringLiteral("RightSec.txt"), false, QPoint(0, 0)},
            {QStringLiteral("C:\\Users\\Bob\\Desktop\\LeftSec.txt"), QStringLiteral("LeftSec.txt"), false, QPoint(0, 0)}
        };

        const QRect primaryWork(0, 0, 3840, 2088);
        const QVector<QRect> allWorkRects = {
            QRect(-1920, 0, 1920, 1032),
            primaryWork,
            QRect(3840, 0, 1920, 1032)
        };

        const PlacementPlan multiPlan = computeLayoutPlacement(
            saved, current, primaryWork, 144, NewIconPolicy::AvoidOverlap, allWorkRects);
        QCOMPARE(multiPlan.restoredCount, 3);
        QCOMPARE(multiPlan.targetPositions.value(QStringLiteral("C:\\Users\\Bob\\Desktop\\RightSec.txt")), QPoint(4100, 120));
        QCOMPARE(multiPlan.targetPositions.value(QStringLiteral("C:\\Users\\Bob\\Desktop\\LeftSec.txt")), QPoint(-800, 120));

        // 拔掉两个副屏变为单屏后：原本在副屏的图标必须被安全放回主屏工作区内部，不掉出屏幕外
        const PlacementPlan singlePlan = computeLayoutPlacement(
            saved, current, primaryWork, 144, NewIconPolicy::AvoidOverlap, {primaryWork});
        QCOMPARE(singlePlan.restoredCount, 3);
        const QPoint clampedRight = singlePlan.targetPositions.value(QStringLiteral("C:\\Users\\Bob\\Desktop\\RightSec.txt"));
        const QPoint clampedLeft = singlePlan.targetPositions.value(QStringLiteral("C:\\Users\\Bob\\Desktop\\LeftSec.txt"));
        QVERIFY(primaryWork.contains(clampedRight));
        QVERIFY(primaryWork.contains(clampedLeft));
        QVERIFY(clampedRight != QPoint(40, 40));
        QVERIFY(clampedLeft != QPoint(40, 40));
    }

    void testTwoTierPrimaryFallbackAndEmptyIconGuardAndFullscreenSkip() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_v130_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("v130.json")));

        auto mock = std::make_shared<MockDesktopBackend>();
        mock->icons = {{QStringLiteral("id1"), QStringLiteral("Work"), true, QPoint(240, 180)}};
        DesktopService svc(store, mock, nullptr);
        DisplayMonitor monitor(600);
        DesktopChangeWatcher watcher(6, false);
        HotkeyManager hotkeys;

        // 仅保存了“扩展（4K 主 + 1080p 副）”默认配置
        MonitorSnapshot m4k;
        m4k.monitorRect = QRect(0, 0, 3840, 2160);
        m4k.workRect = QRect(0, 0, 3840, 2088);
        m4k.dpi = 144;
        m4k.primary = true;
        MonitorSnapshot mSec;
        mSec.monitorRect = QRect(3840, 0, 1920, 1080);
        mSec.workRect = QRect(3840, 0, 1920, 1032);
        mSec.dpi = 96;
        mSec.primary = false;
        const DisplayTopology tExtend = buildDisplayTopology({m4k, mSec});
        const DisplayTopology tSingle4K = buildDisplayTopology({m4k});

        LayoutProfile saved;
        QString err;
        QVERIFY(svc.saveCurrentLayout(tExtend, QStringLiteral("扩展4K"), saved, err));

        // 1. 0 图标空保护：explorer 重启瞬间读到 0 个图标，绝不覆写
        mock->icons.clear();
        QCOMPARE(svc.tryAutoSaveIfChanged(tExtend, false, true, saved, err), AutoSaveOutcome::NotNeeded);
        QCOMPARE(store.defaultProfileByFingerprint(tExtend.fingerprint)->icons.size(), 1);

        // 2. 切到从未保存过的“仅 4K 单屏” -> 两级兜底匹配立即借用 4K 主屏布局把挤乱的图标归位
        mock->icons = {{QStringLiteral("id1"), QStringLiteral("Work"), true, QPoint(900, 900)}};
        GuardianController guardian(store, svc, monitor, watcher, hotkeys);
        guardian.setTopologyProviderForTest([&]() { return tSingle4K; });
        bool simFullscreen = false;
        guardian.setFullscreenProviderForTest([&]() { return simFullscreen; });

        guardian.onTopologySettled(tSingle4K);
        QCOMPARE(mock->icons[0].pos, QPoint(240, 180));

        // 3. 全屏游戏态切到新分辨率 -> 不触发建档
        simFullscreen = true;
        MonitorSnapshot mGame;
        mGame.monitorRect = QRect(0, 0, 1280, 960);
        mGame.workRect = QRect(0, 0, 1280, 960);
        mGame.dpi = 96;
        mGame.primary = true;
        const DisplayTopology tGame = buildDisplayTopology({mGame});
        guardian.onTopologySettled(tGame);
        QVERIFY(!store.defaultProfileByFingerprint(tGame.fingerprint).has_value());
    }

    void testOffscreenUiSmoke() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_ui_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("ui.json")));
        auto mock = std::make_shared<MockDesktopBackend>();
        mock->icons = {{QStringLiteral("a"), QStringLiteral("FolderA"), true, QPoint(40, 40)}};
        DesktopService svc(store, mock, nullptr);
        DisplayMonitor monitor(1500);
        DesktopChangeWatcher watcher(6, false);
        HotkeyManager hotkeys;
        GuardianController guardian(store, svc, monitor, watcher, hotkeys);

        deskmoor::ui::applyGlobalLightStyle(*qApp);

        deskmoor::ui::MainWindow win(store, svc, monitor, guardian);
        win.resize(1040, 660);
        auto* list = win.findChild<QListWidget*>();
        QVERIFY(list != nullptr);
        QCOMPARE(list->textElideMode(), Qt::ElideNone);
        QVERIFY(list->wordWrap());
        QVERIFY(!win.grab().isNull());

        deskmoor::ui::OnboardingDialog onb(store.settings().hotkeys);
        QVERIFY(!onb.grab().isNull());

        deskmoor::ui::SettingsDialog dlg(store.settings(), false);
        QVERIFY(!dlg.hasPendingChanges());
        auto* applyBtn = dlg.findChild<QPushButton*>(QStringLiteral("PrimaryBtn"));
        QVERIFY(applyBtn != nullptr);
        QVERIFY(!applyBtn->isEnabled());
        QVERIFY(!dlg.grab().isNull());
    }

    void testExportResolutionNamingAndDedicatedDir() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_export_XXXXXX"));
        QVERIFY(dir.isValid());
        const QString fakeAppDir = dir.filePath(QStringLiteral("AppBin"));
        QVERIFY(QDir().mkpath(fakeAppDir));

        const QString resolvedDefault = ConfigStore::defaultExportDirectory(fakeAppDir);
        QCOMPARE(QDir::cleanPath(resolvedDefault), QDir::cleanPath(QDir(fakeAppDir).filePath(QStringLiteral("Exports"))));

        AppSettings s;
        QCOMPARE(QDir::cleanPath(ConfigStore::resolveExportDirectory(s, fakeAppDir)),
                 QDir::cleanPath(QDir(fakeAppDir).filePath(QStringLiteral("Exports"))));

        const QString customDir = dir.filePath(QStringLiteral("MyCustomExports"));
        s.exportDirectory = customDir;
        QCOMPARE(QDir::cleanPath(ConfigStore::resolveExportDirectory(s, fakeAppDir)),
                 QDir::cleanPath(customDir));

        const QDateTime fixedTime(QDate(2026, 12, 31), QTime(16, 55, 10));

        LayoutProfile pSingle;
        pSingle.isCustom = false;
        pSingle.fingerprint = QStringLiteral("P_1920x1080@96");
        pSingle.readableLabel = QStringLiteral("[单屏] 1920×1080 (100%)");
        pSingle.primaryWidth = 1920;
        pSingle.primaryHeight = 1080;
        pSingle.primaryDpi = 96;
        QCOMPARE(ConfigStore::buildResolutionExportFileName(pSingle, fixedTime),
                 QStringLiteral("1920x1080@100%_单屏_20261231_165510.json"));

        LayoutProfile pExtend;
        pExtend.isCustom = true;
        pExtend.profileId = QStringLiteral("custom::demo-01");
        pExtend.fingerprint = QStringLiteral("P_3840x2160@144__S_1920x1080@96");
        pExtend.alias = QStringLiteral("办公:4K/演示?配置");
        pExtend.readableLabel = QStringLiteral("[扩展] 3840×2160 (150%) + 1920×1080 (100%)");
        pExtend.primaryWidth = 3840;
        pExtend.primaryHeight = 2160;
        pExtend.primaryDpi = 144;
        const QString extendName = ConfigStore::buildResolutionExportFileName(pExtend, fixedTime);
        QVERIFY(extendName.startsWith(QStringLiteral("3840x2160@150%+1920x1080@100%_扩展_办公_4K_演示_配置_20261231_165510.json")));
        QVERIFY(!extendName.contains(QLatin1Char(':')));
        QVERIFY(!extendName.contains(QLatin1Char('?')));

        // 验证单条导出与无损导入、exportDirectory 持久化
        const QString cfgPath = dir.filePath(QStringLiteral("cfg.json"));
        ConfigStore store(cfgPath);
        QString err;
        s.exportDirectory = customDir;
        QVERIFY(store.updateSettings(s, err));

        pSingle.icons = {{QStringLiteral("id1"), QStringLiteral("Doc"), false, QPoint(32, 32)}};
        QVERIFY(store.upsertProfile(pSingle, err));
        pExtend.icons = {{QStringLiteral("id2"), QStringLiteral("Work"), true, QPoint(64, 64)}};
        QVERIFY(store.upsertProfile(pExtend, err));

        const QString singleExportPath = dir.filePath(QStringLiteral("single.json"));
        QVERIFY(store.exportProfileToFile(pSingle.effectiveId(), singleExportPath, err));

        ConfigStore targetStore(dir.filePath(QStringLiteral("target.json")));
        int importedCount = 0;
        QVERIFY(targetStore.importFromFile(singleExportPath, importedCount, err));
        QCOMPARE(importedCount, 1);
        QCOMPARE(targetStore.profiles().size(), 1);
        QVERIFY(targetStore.profiles().first().isCustom);

        ConfigStore reloaded(cfgPath);
        QCOMPARE(reloaded.settings().exportDirectory, customDir);
    }

    void testMainWindowLayoutButtonsNotClippedAndSettingsExportDir() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_ui_layout_XXXXXX"));
        QVERIFY(dir.isValid());
        ConfigStore store(dir.filePath(QStringLiteral("ui.json")));
        auto mock = std::make_shared<MockDesktopBackend>();
        mock->icons = {
            {QStringLiteral("a"), QStringLiteral("FolderA"), true, QPoint(40, 40)},
            {QStringLiteral("b"), QStringLiteral("SecB"), false, QPoint(4000, 60)}
        };
        DesktopService svc(store, mock, nullptr);
        DisplayMonitor monitor(1500);
        DesktopChangeWatcher watcher(6, false);
        HotkeyManager hotkeys;
        GuardianController guardian(store, svc, monitor, watcher, hotkeys);

        deskmoor::ui::applyGlobalLightStyle(*qApp);

        deskmoor::ui::MainWindow win(store, svc, monitor, guardian);
        win.resize(920, 580);
        win.show();
        QCoreApplication::processEvents();

        const auto toolBtns = win.findChildren<QPushButton*>(QStringLiteral("ToolBtn"));
        QCOMPARE(toolBtns.size(), 3);
        for (const QPushButton* btn : toolBtns) {
            QVERIFY2(btn->width() >= btn->minimumSizeHint().width(),
                     qPrintable(QStringLiteral("Button clipped: %1 width=%2 minHint=%3")
                                    .arg(btn->text())
                                    .arg(btn->width())
                                    .arg(btn->minimumSizeHint().width())));
        }

        const auto segBtns = win.findChildren<QPushButton*>(QStringLiteral("SegBtn"));
        QCOMPARE(segBtns.size(), 2);
        QVERIFY(segBtns[0]->isChecked());
        QVERIFY(!segBtns[1]->isChecked());
        segBtns[1]->click();
        QVERIFY(!segBtns[0]->isChecked());
        QVERIFY(segBtns[1]->isChecked());

        deskmoor::ui::SettingsDialog dlg(store.settings(), false);
        auto* exportEdit = dlg.findChild<QLineEdit*>(QStringLiteral("ExportDirEdit"));
        QVERIFY(exportEdit != nullptr);
        QVERIFY(!exportEdit->text().trimmed().isEmpty());
    }

    void testLegacyDeskLockConfigAutoMigration() {
        QTemporaryDir dir(QDir::currentPath() + QStringLiteral("/deskmoor_migrate_XXXXXX"));
        QVERIFY(dir.isValid());

        const QString legacyDir = dir.filePath(QStringLiteral("DeskLock"));
        QVERIFY(QDir().mkpath(legacyDir));
        const QString legacyCfg = QDir(legacyDir).filePath(QStringLiteral("config.json"));
        const QString newCfg = dir.filePath(QStringLiteral("DeskMoor/config.json"));

        {
            ConfigStore legacyStore(legacyCfg);
            AppSettings ls = legacyStore.settings();
            ls.debounceMs = 1500;
            ls.onboardingCompleted = true;
            QString err;
            QVERIFY(legacyStore.updateSettings(ls, err));

            LayoutProfile lp;
            lp.isCustom = false;
            lp.fingerprint = QStringLiteral("P_3840x2160@144");
            lp.alias = QStringLiteral("旧版4K布局");
            lp.readableLabel = QStringLiteral("[单屏] 3840×2160 (150%)");
            lp.primaryWidth = 3840;
            lp.primaryHeight = 2160;
            lp.primaryDpi = 144;
            lp.icons = {{QStringLiteral("id1"), QStringLiteral("Work"), true, QPoint(48, 48)}};
            QVERIFY(legacyStore.upsertProfile(lp, err));
        }

        // 新路径尚不存在，加载时应自动从同级 DeskLock/config.json 无损迁移并保留旧文件
        ConfigStore migratedStore(newCfg);
        QVERIFY(QFile::exists(newCfg));
        QVERIFY(QFile::exists(legacyCfg));
        QCOMPARE(migratedStore.settings().debounceMs, 1500);
        QVERIFY(migratedStore.settings().onboardingCompleted);
        QCOMPARE(migratedStore.profiles().size(), 1);
        QCOMPARE(migratedStore.profiles().first().alias, QStringLiteral("旧版4K布局"));
        QCOMPARE(migratedStore.profiles().first().icons.first().pos, QPoint(48, 48));
    }
};

QTEST_MAIN(DeskMoorTests)
#include "test_deskmoor.moc"
