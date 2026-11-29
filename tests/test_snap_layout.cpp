// SPDX-License-Identifier: GPL-3.0-or-later
#include "snap_layout.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>

#include <iostream>

namespace {
bool expect(bool condition, const char *message)
{
    if (!condition) std::cerr << message << '\n';
    return condition;
}
}

int main()
{
    bool passed = true;
    const QRect screen(-1920, 50, 1601, 901);
    passed &= expect(snapLayoutGeometry(SnapLayout::LeftHalf, screen) == QRect(-1920, 50, 800, 901),
                     "Left-half snapping should occupy the left half of the selected display.");
    passed &= expect(snapLayoutGeometry(SnapLayout::RightHalf, screen) == QRect(-1120, 50, 801, 901),
                     "Right-half snapping should receive any odd-pixel remainder.");
    passed &= expect(snapLayoutGeometry(SnapLayout::TopLeft, screen) == QRect(-1920, 50, 800, 450),
                     "Top-left snapping should occupy one display quadrant.");
    passed &= expect(snapLayoutGeometry(SnapLayout::TopRight, screen) == QRect(-1120, 50, 801, 450),
                     "Top-right snapping should occupy one display quadrant.");
    passed &= expect(snapLayoutGeometry(SnapLayout::BottomLeft, screen) == QRect(-1920, 500, 800, 451),
                     "Bottom-left snapping should receive any odd-pixel remainder.");
    passed &= expect(snapLayoutGeometry(SnapLayout::BottomRight, screen) == QRect(-1120, 500, 801, 451),
                     "Bottom-right snapping should occupy one display quadrant.");
    passed &= expect(snapLayoutGeometry(SnapLayout::LeftHalf, QRect(0, 0, 1, 800)).isNull(),
                     "Invalid display dimensions should be rejected.");

    QString error;
    passed &= expect(!snapWindowWithWmctrl(QString(), QStringLiteral("0x123"), SnapLayout::LeftHalf,
                                           screen, &error)
                         && error.contains(QStringLiteral("wmctrl")),
                     "Missing wmctrl should provide a useful, non-crashing error.");
    passed &= expect(!snapWindowWithWmctrl(QStringLiteral("/not-used"), QStringLiteral("bad-id"),
                                           SnapLayout::LeftHalf, screen, &error)
                         && error.contains(QStringLiteral("ID")),
                     "Window IDs must be validated before invoking wmctrl.");

    QTemporaryDir temp;
    if (!temp.isValid()) {
        std::cerr << "Could not create a temporary directory for the fake wmctrl test\n";
        return 1;
    }
    const QString fakeWmctrl = temp.filePath(QStringLiteral("wmctrl"));
    QFile script(fakeWmctrl);
    if (!script.open(QIODevice::WriteOnly | QIODevice::Text)) {
        std::cerr << "Could not create fake wmctrl executable\n";
        return 1;
    }
    QTextStream stream(&script);
    stream << "#!/bin/sh\nprintf '%s\\n' \"$*\" >> \"$FAKE_WMCTRL_LOG\"\n";
    script.close();
    if (!script.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner)) {
        std::cerr << "Could not mark fake wmctrl executable\n";
        return 1;
    }
    const QString logPath = temp.filePath(QStringLiteral("calls.txt"));
    qputenv("FAKE_WMCTRL_LOG", logPath.toLocal8Bit());
    passed &= expect(snapWindowWithWmctrl(fakeWmctrl, QStringLiteral("0x00aBcD"), SnapLayout::RightHalf,
                                           QRect(0, 0, 1600, 900), &error),
                     "A valid X11 target should be passed to wmctrl.");
    QFile log(logPath);
    if (!log.open(QIODevice::ReadOnly | QIODevice::Text)) {
        std::cerr << "Fake wmctrl did not record invocations\n";
        return 1;
    }
    const QStringList calls = QString::fromUtf8(log.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    passed &= expect(calls.size() == 2, "Snapping should unmaximize then reposition the window.");
    if (calls.size() == 2) {
        passed &= expect(calls.at(0) == QStringLiteral("-ir 0x00aBcD -b remove,maximized_vert,maximized_horz"),
                         "Snap should clear existing maximize state before moving a window.");
        passed &= expect(calls.at(1) == QStringLiteral("-ir 0x00aBcD -e 0,800,0,800,900"),
                         "Snap should pass the requested display geometry to wmctrl.");
    }
    return passed ? 0 : 1;
}
