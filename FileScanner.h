#ifndef FILESCANNER_H
#define FILESCANNER_H

#include <string>
#include <vector>

using namespace std;

class FileScanner
{
public:
    static vector<string> Scan(const string& projectPath);
};

#endif