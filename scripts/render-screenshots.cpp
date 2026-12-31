#include "core/ConfigStore.h"
#include "core/DesktopBackend.h"
#include "core/DesktopChangeWatcher.h"
#include "core/DesktopService.h"
#include "core/DisplayMonitor.h"
#include "core/GuardianController.h"
#include "core/HotkeyManager.h"
#include "ui/GlassStyle.h"
#include "ui/MainWindow.h"
#include "ui/OnboardingDialog.h"
#include "ui/SettingsDialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QPixmap>

#include <iostream>

using namespace desklock;

namespace {

class SanitizedMockBackend : public IDesktopBackend {
public:
    QVector<DesktopIconItem> icons;

    QString backendName() const override { return QStringLiteral("IFolderView COM"); }
    bool listIcons(QVector<DesktopIconItem>& outIcons, QString&) override {
        outIcons = icons;
        return true;
    }
    bool applyPositions(const QHash<QString, QPoint>&, int& outMovedCount, QString&) override {
        outMovedCount = 0;
        return true;
    }
    bool isAutoArrangeEnabled(bool& outEnabled, QString&) override {
        outEnabled = false;
        return true;
    }
    bool setAutoArrangeEnabled(bool, QString&) override { return true; }
};

QVector<DesktopIconItem> makeSampleIcons() {
    return {
        {QStringLiteral("sample::work"), QStringLiteral("工作文档"), true, QPoint(36, 36)},
        {QStringLiteral("sample::projects"), QStringLiteral("开源项目"), true, QPoint(36, 150)},
        {QStringLiteral("sample::design"), QStringLiteral("设计素材"), true, QPoint(36, 264)},
        {QStringLiteral("sample::archive"), QStringLiteral("归档资料"), true, QPoint(36, 378)},
        {QStringLiteral("sample::tools"), QStringLiteral("常用工具"), true, QPoint(36, 492)},
        {QStringLiteral("sample::notes"), QStringLiteral("会议纪要.docx"), false, QPoint(150, 36)},
        {QStringLiteral("sample::plan"), QStringLiteral("季度计划.xlsx"), false, QPoint(150, 150)},
        {QStringLiteral("sample::readme"), QStringLiteral("使用说明.md"), false, QPoint(150, 264)},
        {QStringLiteral("sample::browser"), QStringLiteral("浏览器"), false, QPoint(3500, 36)},
        {QStringLiteral("sample::editor"), QStringLiteral("代码编辑器"), false, QPoint(3500, 150)},
        {QStringLiteral("sample::terminal"), QStringLiteral("终端控制台"), false, QPoint(3500, 264)},
        {QStringLiteral("sample::music"), QStringLiteral("音乐播放器"), false, QPoint(3500, 378)},
        {QStringLiteral("sample::sec1"), QStringLiteral("副屏参考文档"), true, QPoint(3980, 48)},
        {QStringLiteral("sample::sec2"), QStringLiteral("监控看板.url"), false, QPoint(3980, 160)},
        {QStringLiteral("sample::sec3"), QStringLiteral("临时下载"), true, QPoint(4120, 48)},
        {QStringLiteral("sample::sec4"), QStringLiteral("测试截图"), true, QPoint(4120, 160)},
        {QStringLiteral("sample::trash"), QStringLiteral("回收站"), false, QPoint(3680, 1940)},
        {QStringLiteral("sample::thispc"), QStringLiteral("此电脑"), false, QPoint(3680, 1820)}
    };
}

}  // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    if (argc < 3) {
        std::cerr << "Usage: desklock_screenshots <output_dir> <temp_dir>\n";
        return 1;
    }

    const QString outDirPath = QString::fromLocal8Bit(argv[1]);
    const QString tmpDirPath = QString::fromLocal8Bit(argv[2]);
    QDir().mkpath(outDirPath);
    QDir().mkpath(tmpDirPath);

    desklock::ui::applyGlobalLightStyle(app);

    const QString cfgPath = QDir(tmpDirPath).filePath(QStringLiteral("demo-config.json"));
    QFile::remove(cfgPath);
    ConfigStore store(cfgPath);

    AppSettings settings = store.settings();
    settings.onboardingCompleted = true;
    QString err;
    store.updateSettings(settings, err);

    const QVector<DesktopIconItem> sampleIcons = makeSampleIcons();

    LayoutProfile p4kExtend;
    p4kExtend.isCustom = false;
    p4kExtend.fingerprint = QStringLiteral("P_3840x2160@144__S_1920x1080@96");
    p4kExtend.profileId = QStringLiteral("default::") + p4kExtend.fingerprint;
    p4kExtend.alias = QStringLiteral("办公外接 4K 双屏（主屏 + 扩展副屏）");
    p4kExtend.readableLabel = QStringLiteral("3840×2160 (150%) + 1920×1080 (100%)");
    p4kExtend.savedAtIso = QStringLiteral("2026-12-31T14:20:00");
    p4kExtend.primaryWidth = 3840;
    p4kExtend.primaryHeight = 2160;
    p4kExtend.primaryDpi = 144;
    p4kExtend.workRect = QRect(0, 0, 3840, 2088);
    p4kExtend.icons = sampleIcons;
    p4kExtend.previousIcons = sampleIcons;
    p4kExtend.previousSavedAtIso = QStringLiteral("2026-12-31T10:00:00");
    store.upsertProfile(p4kExtend, err, false);

    LayoutProfile pLaptop;
    pLaptop.isCustom = false;
    pLaptop.fingerprint = QStringLiteral("P_1920x1080@96");
    pLaptop.profileId = QStringLiteral("default::") + pLaptop.fingerprint;
    pLaptop.alias = QStringLiteral("移动办公笔记本单屏");
    pLaptop.readableLabel = QStringLiteral("1920×1080 (100%)");
    pLaptop.savedAtIso = QStringLiteral("2026-12-31T09:15:00");
    pLaptop.primaryWidth = 1920;
    pLaptop.primaryHeight = 1080;
    pLaptop.primaryDpi = 96;
    pLaptop.workRect = QRect(0, 0, 1920, 1032);
    pLaptop.icons = sampleIcons.mid(0, 12);
    store.upsertProfile(pLaptop, err, false);

    LayoutProfile pCustomDemo;
    pCustomDemo.isCustom = true;
    pCustomDemo.profileId = QStringLiteral("custom::demo-presentation-001");
    pCustomDemo.fingerprint = QStringLiteral("P_3840x2160@144");
    pCustomDemo.alias = QStringLiteral("极简演示专用布局（与默认配置完全独立）");
    pCustomDemo.readableLabel = QStringLiteral("3840×2160 (150%)");
    pCustomDemo.savedAtIso = QStringLiteral("2026-12-31T15:30:00");
    pCustomDemo.primaryWidth = 3840;
    pCustomDemo.primaryHeight = 2160;
    pCustomDemo.primaryDpi = 144;
    pCustomDemo.workRect = QRect(0, 0, 3840, 2088);
    pCustomDemo.icons = sampleIcons.mid(0, 8);
    store.upsertProfile(pCustomDemo, err, false);

    auto mock = std::make_shared<SanitizedMockBackend>();
    mock->icons = sampleIcons;
    DesktopService svc(store, mock, nullptr);
    DisplayMonitor monitor(600);
    DesktopChangeWatcher watcher(6, false);
    HotkeyManager hotkeys;
    GuardianController guardian(store, svc, monitor, watcher, hotkeys);

    // 1. 主界面截图（顶部标签替换为纯示例脱敏分辨率）
    desklock::ui::MainWindow mainWin(store, svc, monitor, guardian);
    if (auto* badge = mainWin.findChild<QLabel*>(QStringLiteral("BadgeChip"))) {
        badge->setText(QStringLiteral("[扩展] 3840×2160 (150%) + 1920×1080 (100%)"));
    }
    mainWin.resize(1100, 680);
    mainWin.layout()->activate();
    const QPixmap mainPm = mainWin.grab();
    mainPm.save(QDir(outDirPath).filePath(QStringLiteral("main-window.png")), "PNG");

    // 2. 设置与快捷键中心截图（模拟改动一项触发“未生效修改”橙色高亮提醒态，并将导出目录设为脱敏示例路径）
    desklock::ui::SettingsDialog settingsDlg(settings, true);
    settingsDlg.resize(640, 680);
    settingsDlg.ensurePolished();
    if (auto* exportEdit = settingsDlg.findChild<QLineEdit*>(QStringLiteral("ExportDirEdit"))) {
        exportEdit->setText(QStringLiteral("D:\\Programs\\DeskLock\\Exports"));
    }
    if (auto* chk = settingsDlg.findChild<QCheckBox*>()) {
        chk->toggle();
    }
    const QPixmap settingsPm = settingsDlg.grab();
    settingsPm.save(QDir(outDirPath).filePath(QStringLiteral("settings-dialog.png")), "PNG");

    // 3. 新手引导截图
    desklock::ui::OnboardingDialog onboardingDlg(settings.hotkeys);
    onboardingDlg.ensurePolished();
    const QPixmap guidePm = onboardingDlg.grab();
    guidePm.save(QDir(outDirPath).filePath(QStringLiteral("onboarding-guide.png")), "PNG");

    return 0;
}
