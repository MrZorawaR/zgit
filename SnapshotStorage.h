#ifndef SNAPSHOTSTORAGE_H
#define SNAPSHOTSTORAGE_H

#include <string>

#include "Snapshot.h"

using namespace std;

class SnapshotStorage
{
public:
    static bool Save(
        const string& filePath,
        const Snapshot& snapshot
    );

    static bool Load(
        const string& filePath,
        Snapshot& snapshot
    );
};

#endif