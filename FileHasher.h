#pragma once

#include <string>

using namespace std;

class FileHasher
{
public:
    static string SHA256(const string& filePath);
};