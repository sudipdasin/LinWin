// SPDX-License-Identifier: GPL-3.0-or-later
#include "snap_layout.h"

#include <QProcess>
#include <QRegularExpression>

QRect snapLayoutGeometry(SnapLayout layout, const QRect &availableGeometry)
{
    if (!availableGeometry.isValid() || availableGeometry.width() < 2 || availableGeometry.height() < 2)
        return {};

    const int leftWidth = availableGeometry.width() / 2;
    const int rightWidth = availableGeometry.width() - leftWidth;
    const int topHeight = availableGeometry.height() / 2;
    const int bottomHeight = availableGeometry.height() - topHeight;
    const int left = availableGeometry.left();
    const int right = left + leftWidth;
    const int top = availableGeometry.top();
    const int bottom = top + topHeight;

    switch (layout) {
    case SnapLayout::LeftHalf:
        return {left, top, leftWidth, availableGeometry.height()};
    case SnapLayout::RightHalf:
        return {right, top, rightWidth, availableGeometry.height()};
    case SnapLayout::TopLeft:
        return {left, top, leftWidth, topHeight};
    case SnapLayout::TopRight:
        return {right, top, rightWidth, topHeight};
    case SnapLayout::BottomLeft:
        return {left, bottom, leftWidth, bottomHeight};
    case SnapLayout::BottomRight:
        return {right, bottom, rightWidth, bottomHeight};
    }
    return {};
}

bool snapWindowWithWmctrl(const QString &wmctrlPath, const QString &windowId,
                          SnapLayout layout, const QRect &availableGeometry,
                          QString *errorMessage)
{
    const auto fail = [errorMessage](const QString &message) {
        if (errorMessage != nullptr) *errorMessage = message;
        return false;
    };
    static const QRegularExpression validWindowId(QStringLiteral("^0x[0-9a-fA-F]+$"));
    if (wmctrlPath.isEmpty()) return fail(QObject::tr("Install wmctrl to enable X11 window layouts."));
    if (!validWindowId.match(windowId).hasMatch()) return fail(QObject::tr("The selected window ID is invalid."));

    const QRect geometry = snapLayoutGeometry(layout, availableGeometry);
    if (!geometry.isValid()) return fail(QObject::tr("The selected screen has no usable area for a window layout."));

    const int unmaximizeResult = QProcess::execute(wmctrlPath, {
        QStringLiteral("-ir"), windowId, QStringLiteral("-b"),
        QStringLiteral("remove,maximized_vert,maximized_horz")
    });
    if (unmaximizeResult != 0) return fail(QObject::tr("Could not prepare the selected window for snapping."));

    const QString geometryArgument = QStringLiteral("0,%1,%2,%3,%4")
        .arg(geometry.x()).arg(geometry.y()).arg(geometry.width()).arg(geometry.height());
    const int moveResult = QProcess::execute(wmctrlPath, {
        QStringLiteral("-ir"), windowId, QStringLiteral("-e"), geometryArgument
    });
    if (moveResult != 0) return fail(QObject::tr("The window manager could not apply this layout."));
    return true;
}
