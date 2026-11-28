// SPDX-License-Identifier: GPL-3.0-or-later
#include "file_search.h"

#include <QDir>
#include <QFileInfo>

FileSearchResult searchFilesRecursively(const QString &rootPath, const QString &query,
                                        const std::atomic_bool *cancelled,
                                        qsizetype maxEntries, qsizetype maxResults,
                                        int maxDepth)
{
    FileSearchResult result;
    const QString needle = query.trimmed();
    const QFileInfo rootInfo(rootPath);
    if (needle.isEmpty() || !rootInfo.isDir() || !rootInfo.isReadable()
        || maxEntries <= 0 || maxResults <= 0 || maxDepth < 0) {
        return result;
    }

    struct PendingDirectory {
        QString path;
        int depth;
    };
    QList<PendingDirectory> pending{{rootInfo.canonicalFilePath().isEmpty()
                                        ? rootInfo.absoluteFilePath()
                                        : rootInfo.canonicalFilePath(), 0}};
    while (!pending.isEmpty()) {
        if (cancelled != nullptr && cancelled->load(std::memory_order_relaxed)) {
            result.cancelled = true;
            break;
        }
        const PendingDirectory current = pending.takeLast();
        const QFileInfoList entries = QDir(current.path).entryInfoList(
            QDir::AllEntries | QDir::NoDotAndDotDot,
            QDir::Name | QDir::DirsFirst);
        for (const QFileInfo &entry : entries) {
            if (cancelled != nullptr && cancelled->load(std::memory_order_relaxed)) {
                result.cancelled = true;
                break;
            }
            if (entry.isSymLink()) {
                continue;
            }
            ++result.entriesScanned;
            if (entry.fileName().contains(needle, Qt::CaseInsensitive)) {
                result.paths.push_back(entry.absoluteFilePath());
                if (result.paths.size() >= maxResults) {
                    result.limitReached = true;
                    break;
                }
            }
            if (entry.isDir() && entry.isReadable()) {
                if (current.depth < maxDepth) {
                    pending.push_back({entry.absoluteFilePath(), current.depth + 1});
                } else {
                    result.limitReached = true;
                }
            }
            if (result.entriesScanned >= maxEntries) {
                result.limitReached = true;
                break;
            }
        }
        if (result.cancelled || result.limitReached) {
            break;
        }
    }
    return result;
}
