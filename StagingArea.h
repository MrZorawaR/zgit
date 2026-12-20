
#ifndef STAGINGAREA_H
#define STAGINGAREA_H

#include <string>
#include <vector>

#include "FileRecord.h"

using namespace std;

class StagingArea
{
public:
    static bool Add(
        const string& projectPath,
        const string& metadataPath,
        const string& filePath
    );

    static vector<FileRecord> Load(
        const string& metadataPath
    );

    static bool Clear(
        const string& metadataPath
    );
};

#endif
