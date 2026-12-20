
#ifndef STATUS_H
#define STATUS_H

#include <string>

using namespace std;

class Status
{
public:
    static void Show(const string& projectPath,
                     const string& metadataPath);
};

#endif
