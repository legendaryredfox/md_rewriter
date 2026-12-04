#include "romimage.h"

#include <QCoreApplication>

namespace RomImage {

namespace {

QString humanSize(qint64 bytes)
{
    if (bytes >= 1024 * 1024 && bytes % (1024 * 1024) == 0)
        return QCoreApplication::translate("RomImage", "%1 MiB").arg(bytes / (1024 * 1024));
    if (bytes % 1024 == 0)
        return QCoreApplication::translate("RomImage", "%1 KiB").arg(bytes / 1024);
    return QCoreApplication::translate("RomImage", "%1 bytes").arg(bytes);
}

quint32 be32(const QByteArray &d, int at)
{
    return (static_cast<quint32>(static_cast<quint8>(d.at(at))) << 24)
         | (static_cast<quint32>(static_cast<quint8>(d.at(at + 1))) << 16)
         | (static_cast<quint32>(static_cast<quint8>(d.at(at + 2))) << 8)
         |  static_cast<quint32>(static_cast<quint8>(d.at(at + 3)));
}

quint16 be16(const QByteArray &d, int at)
{
    return static_cast<quint16>((static_cast<quint8>(d.at(at)) << 8) | static_cast<quint8>(d.at(at + 1)));
}

bool hasSega(const QByteArray &image)
{
    return image.size() >= kMinRomBytes && (image.mid(0x100, 4) == "SEGA" || image.mid(0x101, 4) == "SEGA");
}

// Printable ASCII of a header text field, spaces collapsed. Japanese titles are Shift-JIS and cannot be
// shown this way: `ok` is false when the field has any byte above 0x7E.
QString headerText(const QByteArray &image, int at, int length, bool *ok = nullptr)
{
    QString s;
    bool ascii = true;
    for (int i = at; i < at + length; ++i) {
        const quint8 c = static_cast<quint8>(image.at(i));
        if (c >= 0x20 && c <= 0x7E)
            s += QLatin1Char(static_cast<char>(c));
        else if (c > 0x7E)
            ascii = false;
        else
            s += QLatin1Char(' ');
    }
    if (ok)
        *ok = ascii;
    return s.simplified();
}

// 0x1F0: old headers list letters (J Japan, U Americas, E Europe); later ones use one hex digit whose
// bits are 1 Japan, 2 Asia (50 Hz), 4 Americas, 8 Europe.
QString regionText(const QByteArray &image)
{
    const QString raw = headerText(image, 0x1F0, 3);
    QStringList names;
    if (raw.contains(QLatin1Char('J')))
        names << QCoreApplication::translate("RomImage", "Japan");
    if (raw.contains(QLatin1Char('U')))
        names << QCoreApplication::translate("RomImage", "Americas");
    if (raw.contains(QLatin1Char('E')))
        names << QCoreApplication::translate("RomImage", "Europe");
    if (names.isEmpty() && raw.size() == 1) {
        bool hex = false;
        const int bits = raw.toInt(&hex, 16);
        if (hex) {
            if (bits & 1)
                names << QCoreApplication::translate("RomImage", "Japan");
            if (bits & 2)
                names << QCoreApplication::translate("RomImage", "Asia (50 Hz)");
            if (bits & 4)
                names << QCoreApplication::translate("RomImage", "Americas");
            if (bits & 8)
                names << QCoreApplication::translate("RomImage", "Europe");
        }
    }
    if (names.isEmpty())
        return raw;
    return names.join(QStringLiteral(", ")) + QStringLiteral(" (") + raw + QLatin1Char(')');
}

// 0x190: one letter per device the game supports.
QString devicesText(const QByteArray &image)
{
    const QString raw = headerText(image, 0x190, 16);
    QStringList names;
    for (const QChar c : raw) {
        QString name;
        switch (c.toLatin1()) {
        case 'J': name = QCoreApplication::translate("RomImage", "3-button pad"); break;
        case '6': name = QCoreApplication::translate("RomImage", "6-button pad"); break;
        case '0': name = QCoreApplication::translate("RomImage", "Master System pad"); break;
        case '4': name = QCoreApplication::translate("RomImage", "multitap"); break;
        case 'M': name = QCoreApplication::translate("RomImage", "mouse"); break;
        case 'K': name = QCoreApplication::translate("RomImage", "keyboard"); break;
        case 'L': name = QCoreApplication::translate("RomImage", "Activator"); break;
        case 'G': name = QCoreApplication::translate("RomImage", "light gun"); break;
        case 'B': name = QCoreApplication::translate("RomImage", "trackball"); break;
        case 'V': name = QCoreApplication::translate("RomImage", "paddle"); break;
        case 'A': name = QCoreApplication::translate("RomImage", "analog joystick"); break;
        case 'T': name = QCoreApplication::translate("RomImage", "tablet"); break;
        case 'R': name = QCoreApplication::translate("RomImage", "serial port"); break;
        case 'P': name = QCoreApplication::translate("RomImage", "printer"); break;
        case 'F': name = QCoreApplication::translate("RomImage", "floppy drive"); break;
        case 'C': name = QCoreApplication::translate("RomImage", "CD-ROM"); break;
        default: break;
        }
        if (!name.isEmpty() && !names.contains(name))
            names << name;
    }
    return names.join(QStringLiteral(", "));
}

// 0x1B0: "RA", type, 0x20 (0x40 for a serial EEPROM), start and end address. Type bit 6 = kept by a
// battery; bits 4-3: 00 every byte, 10 even bytes only, 11 odd bytes only.
QString saveText(const QByteArray &image)
{
    if (image.mid(0x1B0, 2) != "RA")
        return QCoreApplication::translate("RomImage", "not declared in the header");
    const quint8 type = static_cast<quint8>(image.at(0x1B2));
    const quint8 kind = static_cast<quint8>(image.at(0x1B3));
    if (kind == 0x40)
        return QCoreApplication::translate("RomImage", "serial EEPROM");
    const quint32 start = be32(image, 0x1B4);
    const quint32 end = be32(image, 0x1B8);
    if (end < start)
        return QCoreApplication::translate("RomImage", "declared, with an invalid address range");
    const int lanes = (type >> 3) & 3;
    const qint64 bytes = lanes >= 2 ? (static_cast<qint64>(end) - start) / 2 + 1 : static_cast<qint64>(end) - start + 1;
    QString text = humanSize(bytes);
    if (lanes == 2)
        text += QCoreApplication::translate("RomImage", " on even bytes");
    else if (lanes == 3)
        text += QCoreApplication::translate("RomImage", " on odd bytes");
    text += (type & 0x40) ? QCoreApplication::translate("RomImage", ", battery-backed")
                          : QCoreApplication::translate("RomImage", ", not battery-backed");
    return text;
}

} // namespace

QStringList describeHeader(const QByteArray &image)
{
    QStringList lines;
    if (!hasSega(image))
        return lines;
    const auto line = [&lines](const char *label, const QString &value) {
        if (!value.isEmpty())
            lines << QCoreApplication::translate("RomImage", label) + QStringLiteral(": ") + value;
    };
    bool domesticAscii = false;
    const QString domestic = headerText(image, 0x120, 48, &domesticAscii);
    const QString overseas = headerText(image, 0x150, 48);
    line(QT_TRANSLATE_NOOP("RomImage", "Title"), overseas.isEmpty() && domesticAscii ? domestic : overseas);
    if (domesticAscii && !overseas.isEmpty() && domestic.compare(overseas, Qt::CaseInsensitive) != 0)
        line(QT_TRANSLATE_NOOP("RomImage", "Title (Japan)"), domestic);
    line(QT_TRANSLATE_NOOP("RomImage", "System"), headerText(image, 0x100, 16));
    line(QT_TRANSLATE_NOOP("RomImage", "Copyright"), headerText(image, 0x110, 16));
    line(QT_TRANSLATE_NOOP("RomImage", "Serial"), headerText(image, 0x180, 14));
    line(QT_TRANSLATE_NOOP("RomImage", "Region"), regionText(image));
    line(QT_TRANSLATE_NOOP("RomImage", "Controllers"), devicesText(image));
    const quint32 romEnd = be32(image, 0x1A4);
    if (romEnd >= 0x1FF)
        line(QT_TRANSLATE_NOOP("RomImage", "ROM size in the header"), humanSize(static_cast<qint64>(romEnd) + 1));
    line(QT_TRANSLATE_NOOP("RomImage", "Save memory"), saveText(image));
    const quint16 stored = be16(image, 0x18E);
    const qint64 declared = static_cast<qint64>(romEnd) + 1;
    if (stored == 0)
        line(QT_TRANSLATE_NOOP("RomImage", "Checksum"), QCoreApplication::translate("RomImage", "not set"));
    else if (romEnd >= 0x1FF && declared <= image.size() && computeChecksum(image, declared) == stored)
        line(QT_TRANSLATE_NOOP("RomImage", "Checksum"),
             QCoreApplication::translate("RomImage", "0x%1, matches the data")
                 .arg(QString::number(stored, 16).rightJustified(4, QLatin1Char('0')).toUpper()));
    return lines;
}

bool looksLikeSmd(const QByteArray &file)
{
    const qint64 n = file.size();
    if (n <= kSmdHeaderBytes || (n - kSmdHeaderBytes) % kSmdBlockBytes != 0)
        return false;
    return static_cast<quint8>(file.at(8)) == 0xAA && static_cast<quint8>(file.at(9)) == 0xBB;
}

QByteArray convertSmd(const QByteArray &file)
{
    if (!looksLikeSmd(file))
        return QByteArray();
    const qint64 blocks = (file.size() - kSmdHeaderBytes) / kSmdBlockBytes;
    QByteArray out(static_cast<int>(blocks * kSmdBlockBytes), '\0');
    const int half = static_cast<int>(kSmdBlockBytes / 2);
    for (qint64 b = 0; b < blocks; ++b) {
        const char *src = file.constData() + kSmdHeaderBytes + b * kSmdBlockBytes;
        char *dst = out.data() + b * kSmdBlockBytes;
        for (int i = 0; i < half; ++i) {
            dst[2 * i + 1] = src[i];          // first half: odd bytes
            dst[2 * i] = src[half + i];       // second half: even bytes
        }
    }
    return out;
}

quint16 computeChecksum(const QByteArray &image, qint64 endExclusive)
{
    quint32 sum = 0;
    const qint64 end = qMin<qint64>(endExclusive, image.size()) & ~qint64(1);
    for (qint64 i = 0x200; i < end; i += 2)
        sum += be16(image, static_cast<int>(i));
    return static_cast<quint16>(sum & 0xFFFF);
}

QStringList headerWarnings(const QByteArray &image)
{
    QStringList w;
    if (image.size() < kMinRomBytes)
        return w;
    if (image.mid(0x100, 4) != "SEGA" && image.mid(0x101, 4) != "SEGA") {
        w << QCoreApplication::translate("RomImage", "There is no \"SEGA\" at offset 0x100. This does not look like a Mega Drive ROM "
                "(or it is a file in another format). It will be written anyway.");
        return w;   // the other header fields mean nothing then
    }
    const quint32 romEnd = be32(image, 0x1A4);
    const qint64 declared = static_cast<qint64>(romEnd) + 1;
    if (romEnd >= 0x1FF && declared > image.size()) {
        w << QCoreApplication::translate("RomImage", "The header says the ROM is %1 but the file has only %2: the dump may be truncated.")
                 .arg(humanSize(declared), humanSize(image.size()));
        return w;
    }
    if (romEnd >= 0x1FF) {
        const quint16 stored = be16(image, 0x18E);
        const quint16 computed = computeChecksum(image, declared);
        if (stored != 0 && stored != computed) {
            w << QCoreApplication::translate("RomImage", "The header checksum (0x%1) does not match the data (0x%2). Hacks and translations "
                    "often have a wrong checksum; the game may still work.")
                     .arg(QString::number(stored, 16).rightJustified(4, QLatin1Char('0')).toUpper(),
                          QString::number(computed, 16).rightJustified(4, QLatin1Char('0')).toUpper());
        }
    }
    return w;
}

qint64 coveringReadSize(qint64 bytes)
{
    static const qint64 sizes[] = { 0x080000, 0x100000, 0x200000, 0x400000, 0x800000 };
    for (qint64 s : sizes) {
        if (bytes <= s)
            return s;
    }
    return 0;
}

Result prepare(const QByteArray &file)
{
    Result r;
    QByteArray image = file;
    if (looksLikeSmd(file)) {
        image = convertSmd(file);
        r.infos << QCoreApplication::translate("RomImage", "This is a Super Magic Drive (.smd) file. It was converted to a plain ROM before writing.");
    }

    if (image.size() % 2 != 0) {
        r.error = QCoreApplication::translate("RomImage", "The file has an odd number of bytes (%1). A Mega Drive ROM always has an even size.").arg(image.size());
        return r;
    }
    if (image.size() < kMinRomBytes) {
        r.error = QCoreApplication::translate("RomImage", "The file is too small (%1 bytes) to be a Mega Drive ROM.").arg(image.size());
        return r;
    }
    if (image.size() > kMaxRomBytes) {
        r.error = QCoreApplication::translate("RomImage", "The ROM is %1. The largest size this device can write and read back is 8 MiB "
                     "(the whole chip of a 64 Mbit cartridge; games above that need a bank-switching mapper the cartridge does not have).")
                      .arg(humanSize(image.size()));
        return r;
    }

    const qint64 cover = coveringReadSize(image.size());
    if (image.size() != cover) {
        r.infos << QCoreApplication::translate("RomImage", "The ROM is %1, not a standard size. It is written as it is; the rest of the chip up to %2 "
                      "stays blank (0xFF).").arg(humanSize(image.size()), humanSize(cover));
    }

    r.data = image;
    r.warnings = headerWarnings(image);
    r.ok = true;
    return r;
}

} // namespace RomImage
