#ifndef SNAPSHOTCOMPARATOR_H
#define SNAPSHOTCOMPARATOR_H

#include <vector>

#include "Snapshot.h"
#include "Change.h"

using namespace std;

class SnapshotComparator
{
public:
    static vector<Change> Compare(
        const Snapshot& oldSnapshot,
        const Snapshot& newSnapshot
    );
};

#endif