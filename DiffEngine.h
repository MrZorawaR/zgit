
#ifndef DIFFENGINE_H
#define DIFFENGINE_H

#include <string>
#include <vector>

using namespace std;

enum DiffType
{
    UNCHANGED,
    LINE_ADDED,
    LINE_REMOVED
};

struct DiffLine
{
    DiffType type;
    string content;
    int lineNumber;
};

class DiffEngine
{
public:
    static vector<DiffLine> Compare(
        const string &oldFilePath,
        const string &newFilePath
    );
};

#endif
