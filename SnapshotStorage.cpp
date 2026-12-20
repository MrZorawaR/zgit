#include "Runtime.h"
#include "SnapshotStorage.h"

#include <fstream>

using namespace std;

bool SnapshotStorage::Save(
    const string& filePath,
    const Snapshot& snapshot)
{
    ofstream file(filePath.c_str());

    if (!file)
    {
        return false;
    }

    for (size_t i = 0; i < snapshot.files.size(); ++i)
    {
        file << snapshot.files[i].path
             << "|"
             << snapshot.files[i].hash
             << "\n";
    }

    file.close();
    return bool(file);
}

bool SnapshotStorage::Load(
    const string& filePath,
    Snapshot& snapshot)
{
    ifstream file(filePath.c_str());

    if (!file)
    {
        return false;
    }

    snapshot.files.clear();
    std::set<string> seen;

    string line;

    while (getline(file, line))
    {
        size_t separator = line.find('|');

        if (separator == string::npos)
        {
            return false;
        }

        FileRecord record;

        record.path = line.substr(0, separator);
        record.hash = line.substr(separator + 1);

        if(!runtime::hashValid(record.hash)||!seen.insert(record.path).second) return false;
        snapshot.files.push_back(record);
    }

    return !file.bad();
}
