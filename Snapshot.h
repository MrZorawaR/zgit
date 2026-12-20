#ifndef SNAPSHOT_H
#define SNAPSHOT_H

#include <vector>
#include "FileRecord.h"

using namespace std;

struct Snapshot
{
    vector<FileRecord> files;
};

#endif