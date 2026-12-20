#include "SnapshotComparator.h"

#include <string>

using namespace std;

vector<Change> SnapshotComparator::Compare(
    const Snapshot& oldSnapshot,
    const Snapshot& newSnapshot)
{
    vector<Change> changes;

    // Check modified and deleted files
    for (size_t i = 0; i < oldSnapshot.files.size(); ++i)
    {
        const FileRecord& oldFile = oldSnapshot.files[i];

        bool found = false;

        for (size_t j = 0; j < newSnapshot.files.size(); ++j)
        {
            const FileRecord& newFile = newSnapshot.files[j];

            if (oldFile.path == newFile.path)
            {
                found = true;

                // Same path, different hash
                if (oldFile.hash != newFile.hash)
                {
                    Change change;

                    change.path = oldFile.path;
                    change.type = MODIFIED;

                    changes.push_back(change);
                }

                break;
            }
        }

        // File existed before but doesn't exist now
        if (!found)
        {
            Change change;

            change.path = oldFile.path;
            change.type = DELETED;

            changes.push_back(change);
        }
    }

    // Check added files
    for (size_t i = 0; i < newSnapshot.files.size(); ++i)
    {
        const FileRecord& newFile = newSnapshot.files[i];

        bool found = false;

        for (size_t j = 0; j < oldSnapshot.files.size(); ++j)
        {
            const FileRecord& oldFile = oldSnapshot.files[j];

            if (newFile.path == oldFile.path)
            {
                found = true;
                break;
            }
        }

        if (!found)
        {
            Change change;

            change.path = newFile.path;
            change.type = ADDED;

            changes.push_back(change);
        }
    }

    return changes;
}