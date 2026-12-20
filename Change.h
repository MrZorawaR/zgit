#ifndef CHANGE_H
#define CHANGE_H

#include <string>

using namespace std;

enum ChangeType
{
    MODIFIED,
    ADDED,
    DELETED
};

struct Change
{
    string path;
    ChangeType type;
};

#endif