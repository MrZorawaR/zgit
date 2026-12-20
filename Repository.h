#ifndef REPOSITORY_H
#define REPOSITORY_H

#include <string>

using namespace std;

class Repository
{
public:
    static bool Initialize(const string& projectPath);
    static bool Exists(const string& projectPath);
    static string GetMetadataPath(const string& projectPath);
};

#endif