#include <QApplication>
#include <QBuffer>
#include <QByteArray>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QVector>

#include <iostream>

namespace {

QImage renderAppIconImage(int size) {
    QImage img(size, size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    const qreal pad = size * 0.06;
    const qreal box = size - 2 * pad;
    QLinearGradient bg(pad, pad, size - pad, size - pad);
    bg.setColorAt(0.0, QColor(59, 130, 246));
    bg.setColorAt(1.0, QColor(14, 165, 233));

    p.setPen(Qt::NoPen);
    p.setBrush(bg);
    p.drawRoundedRect(QRectF(pad, pad, box, box), size * 0.24, size * 0.24);

    p.setBrush(QColor(255, 255, 255, 238));
    const qreal cell = size * 0.21;
    const qreal gap = size * 0.08;
    const qreal start = (size - (cell * 2 + gap)) / 2.0;
    const qreal r = size * 0.05;
    p.drawRoundedRect(QRectF(start, start, cell, cell), r, r);
    p.drawRoundedRect(QRectF(start + cell + gap, start, cell, cell), r, r);
    p.drawRoundedRect(QRectF(start, start + cell + gap, cell, cell), r, r);

    p.setBrush(QColor(250, 204, 21));
    p.drawRoundedRect(QRectF(start + cell + gap, start + cell + gap, cell, cell), r, r);
    return img;
}

bool saveMultiSizeIco(const QString& path, const QVector<int>& sizes) {
    struct Entry {
        int size;
        QByteArray png;
    };
    QVector<Entry> entries;
    for (int s : sizes) {
        QByteArray bytes;
        QBuffer buf(&bytes);
        buf.open(QIODevice::WriteOnly);
        renderAppIconImage(s).save(&buf, "PNG");
        entries.append({s, bytes});
    }

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        return false;
    }
    QDataStream out(&f);
    out.setByteOrder(QDataStream::LittleEndian);
    out << quint16(0) << quint16(1) << quint16(entries.size());

    quint32 offset = 6 + static_cast<quint32>(entries.size()) * 16;
    for (const auto& e : entries) {
        const quint8 wh = (e.size >= 256) ? 0 : static_cast<quint8>(e.size);
        out << wh << wh << quint8(0) << quint8(0)
            << quint16(1) << quint16(32)
            << static_cast<quint32>(e.png.size()) << offset;
        offset += static_cast<quint32>(e.png.size());
    }
    for (const auto& e : entries) {
        f.write(e.png);
    }
    return true;
}

bool saveWelcomeBmp(const QString& path) {
    QImage img(164, 314, QImage::Format_RGB32);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient bg(0, 0, 164, 314);
    bg.setColorAt(0.0, QColor(239, 246, 255));
    bg.setColorAt(0.5, QColor(219, 234, 254));
    bg.setColorAt(1.0, QColor(191, 219, 254));
    p.fillRect(img.rect(), bg);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 130));
    p.drawEllipse(QPointF(30, 60), 56, 56);
    p.drawEllipse(QPointF(140, 260), 70, 70);

    const QImage icon = renderAppIconImage(76);
    p.drawImage(44, 72, icon);

    p.setPen(QColor(15, 23, 42));
    p.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 13, QFont::Bold));
    p.drawText(QRect(10, 166, 144, 32), Qt::AlignCenter, QStringLiteral("DeskLock"));
    p.setPen(QColor(51, 65, 85));
    p.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9));
    p.drawText(QRect(10, 198, 144, 48), Qt::AlignHCenter | Qt::TextWordWrap,
               QStringLiteral("多分辨率桌面布局\n精准锁定与守护"));
    return img.save(path, "BMP");
}

bool saveHeaderBmp(const QString& path) {
    QImage img(150, 57, QImage::Format_RGB32);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient bg(0, 0, 150, 57);
    bg.setColorAt(0.0, QColor(248, 250, 252));
    bg.setColorAt(1.0, QColor(224, 242, 254));
    p.fillRect(img.rect(), bg);

    const QImage icon = renderAppIconImage(38);
    p.drawImage(100, 9, icon);
    return img.save(path, "BMP");
}

}  // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    if (argc < 2) {
        std::cerr << "Usage: render-assets <repo_root>\n";
        return 1;
    }
    const QDir root(QString::fromLocal8Bit(argv[1]));
    root.mkpath(QStringLiteral("assets"));
    root.mkpath(QStringLiteral("packaging/windows/assets"));

    const QString icoPath = root.filePath(QStringLiteral("assets/desklock.ico"));
    const QString welcomePath = root.filePath(QStringLiteral("packaging/windows/assets/welcome.bmp"));
    const QString headerPath = root.filePath(QStringLiteral("packaging/windows/assets/header.bmp"));

    if (!saveMultiSizeIco(icoPath, {16, 24, 32, 48, 64, 128, 256})) {
        std::cerr << "Failed to write desklock.ico\n";
        return 2;
    }
    if (!saveWelcomeBmp(welcomePath) || !saveHeaderBmp(headerPath)) {
        std::cerr << "Failed to write installer bitmaps\n";
        return 3;
    }
    return 0;
}
