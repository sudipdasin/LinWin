// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QStringList>

#include <atomic>

struct FileSearchResult {
    QStringList paths;
    qsizetype entriesScanned = 0;
    bool limitReached = false;
    bool cancelled = false;
};

FileSearchResult searchFilesRecursively(const QString &rootPath, const QString &query,
                                        const std::atomic_bool *cancelled = nullptr,
                                        qsizetype maxEntries = 20000,
                                        qsizetype maxResults = 500,
                                        int maxDepth = 12);
