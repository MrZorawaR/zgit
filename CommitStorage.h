
#ifndef COMMIT_STORAGE_H
#define COMMIT_STORAGE_H

#include <string>
#include "Commit.h"
#include "Snapshot.h"

using namespace std;

class CommitStorage
{
public:
    static bool SaveCommit(
        const string &metadataPath,
        const Snapshot &snapshot,
        const string &message,
        const string &author);

    static bool LoadLatestCommitSnapshot(
        const string &metadataPath,
        Snapshot &snapshot);

    static bool ShowHistory(const string &metadataPath);

    static bool LoadCommitSnapshot(
        const string &metadataPath,
        int commitId,
        Snapshot &snapshot);
};

#endif
