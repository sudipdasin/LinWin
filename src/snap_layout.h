// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QRect>
#include <QString>

enum class SnapLayout {
    LeftHalf,
    RightHalf,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
};

QRect snapLayoutGeometry(SnapLayout layout, const QRect &availableGeometry);
bool snapWindowWithWmctrl(const QString &wmctrlPath, const QString &windowId,
                          SnapLayout layout, const QRect &availableGeometry,
                          QString *errorMessage = nullptr);
