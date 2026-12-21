#include "Runtime.h"

#include <iostream>
#include <string>
#include <vector>
#include <exception>
#include <limits>
#include <filesystem>
#include <fstream>

#include "FileScanner.h"
#include "FileHasher.h"
#include "FileRecord.h"
#include "Snapshot.h"
#include "SnapshotComparator.h"
#include "SnapshotStorage.h"
#include "Repository.h"
#include "CommitStorage.h"
#include "Status.h"
#include "BlobStorage.h"
#include "DiffEngine.h"
#include "CommandHandler.h"

using namespace std;
namespace fs = std::filesystem;

// Create a snapshot of the current project
Snapshot CreateSnapshot(const string &projectPath)
{
    Snapshot snapshot;
    vector<string> files = FileScanner::Scan(projectPath);

    for (size_t i = 0; i < files.size(); ++i)
    {
        try
        {
            FileRecord record;
            record.path = files[i];
            record.hash = FileHasher::SHA256(files[i]);
            snapshot.files.push_back(record);
        }
        catch (const exception &e)
        {
            cout << "Error reading " << files[i]
                 << ": " << e.what() << endl;
        }
    }

    return snapshot;
}

// Convert change type to readable text
string ChangeTypeToString(ChangeType type)
{
    switch (type)
    {
    case MODIFIED:
        return "MODIFIED";
    case ADDED:
        return "ADDED";
    case DELETED:
        return "DELETED";
    default:
        return "UNKNOWN";
    }
}

// Display main menu

void ShowMenu()
{
    cout << "\n========== IVCS ==========\n";
    cout << "1. Create Commit\n";
    cout << "2. View Commit History\n";
    cout << "3. Check Status\n";
    cout << "4. Restore Commit\n";
    cout << "5. Show Differences\n";
    cout << "6. Show Line Differences\n";
    cout << "7. Exit\n";
    cout << "Choose an option: ";
}

// Create a commit
void CreateCommit(const string &projectPath,
                  const string &metadataPath)
{
    // 1. Load the latest committed snapshot
    Snapshot previousSnapshot;

    bool hasPreviousCommit =
        CommitStorage::LoadLatestCommitSnapshot(
            metadataPath, previousSnapshot);

    // 2. Scan current project
    Snapshot currentSnapshot = CreateSnapshot(projectPath);

    cout << "\nFiles scanned: "
         << currentSnapshot.files.size() << endl;

    if (currentSnapshot.files.empty())
    {
        cout << "No files found. Commit cancelled.\n";
        return;
    }

    // 3. Compare against the latest commit
    if (hasPreviousCommit)
    {
        vector<Change> changes =
            SnapshotComparator::Compare(
                previousSnapshot, currentSnapshot);

        if (changes.empty())
        {
            cout << "\nNothing to commit. Working tree is clean.\n";
            return;
        }

        cout << "\nChanges to be committed:\n";

        for (size_t i = 0; i < changes.size(); ++i)
        {
            cout << ChangeTypeToString(changes[i].type)
                 << ": " << changes[i].path << endl;
        }
    }
    else
    {
        cout << "\nNo previous commit found. Creating initial commit.\n";
    }

    // 4. Get commit message and author
    string message;
    string author;

    cout << "\nEnter commit message: ";
    getline(cin >> ws, message);

    if (message.empty())
    {
        cout << "Commit message cannot be empty.\n";
        return;
    }

    cout << "Enter author name: ";
    getline(cin, author);

    if (author.empty())
    {
        cout << "Author name cannot be empty.\n";
        return;
    }

    // 5. Store the contents of all current files
    cout << "\nStoring file contents...\n";

    for (const FileRecord &file : currentSnapshot.files)
    {
        if (!BlobStorage::StoreFile(
                metadataPath,
                file.path,
                file.hash))
        {
            cout << "Commit cancelled: failed to store file content.\n";
            return;
        }
    }

    // 6. Save commit metadata and snapshot
    if (!CommitStorage::SaveCommit(
            metadataPath, currentSnapshot, message, author))
    {
        cout << "Commit failed.\n";
        return;
    }

    cout << "\nCommit created successfully!\n";
}

// Restore a specific commit
void RestoreCommit(
    const string &projectPath,
    const string &metadataPath)
{
    int commitId;

    cout << "\nEnter commit ID to restore: ";

    if (!(cin >> commitId))
    {
        cout << "Invalid commit ID.\n";
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        return;
    }

    // Load and validate the selected commit.
    Snapshot targetSnapshot;

    if (!CommitStorage::LoadCommitSnapshot(
            metadataPath, commitId, targetSnapshot))
    {
        cout << "Could not load the selected commit.\n";
        return;
    }

    // Protect untracked files from being overwritten.
    Snapshot latestSnapshot;

    bool hasCommit =
        CommitStorage::LoadLatestCommitSnapshot(
            metadataPath, latestSnapshot);

    Snapshot currentSnapshot = CreateSnapshot(projectPath);

    if (currentSnapshot.files.empty())
    {
        cout << "Could not scan project files safely. Restore cancelled.\n";
        return;
    }

    if (hasCommit)
    {
        // Keep only files tracked by the latest commit.
        Snapshot trackedCurrentSnapshot;

        for (const FileRecord &current : currentSnapshot.files)
        {
            for (const FileRecord &tracked : latestSnapshot.files)
            {
                if (current.path == tracked.path)
                {
                    trackedCurrentSnapshot.files.push_back(current);
                    break;
                }
            }
        }

        // Detect modifications and deletions of tracked files.
        vector<Change> currentChanges =
            SnapshotComparator::Compare(
                latestSnapshot, trackedCurrentSnapshot);

        if (!currentChanges.empty())
        {
            cout << "\nRestore cancelled: tracked files have changes.\n";
            cout << "Commit or preserve your work first.\n";
            return;
        }
    }

    // Build a list of paths tracked by the latest commit.
    vector<string> trackedPaths;

    for (const FileRecord &record : latestSnapshot.files)
    {
        trackedPaths.push_back(record.path);
    }

    // Reject a target path that exists but is not tracked.
    for (const FileRecord &target : targetSnapshot.files)
    {
        bool tracked = false;

        for (const string &path : trackedPaths)
        {
            if (path == target.path)
            {
                tracked = true;
                break;
            }
        }

        if (!tracked && fs::exists(target.path))
        {
            cout << "\nRestore cancelled: an untracked file would be overwritten:\n"
                 << target.path << '\n';
            return;
        }
    }

    cout << "\nYou are about to restore commit "
         << commitId << ".\n";
    cout << "This will overwrite files tracked by that commit.\n";
    cout << "Continue? (y/n): ";

    char confirm;
    cin >> confirm;

    if (confirm != 'y' && confirm != 'Y')
    {
        cout << "Restore cancelled.\n";
        return;
    }

    // Restore each file from its stored blob.
    for (const FileRecord &record : targetSnapshot.files)
    {
        if (!BlobStorage::RestoreFile(
                metadataPath,
                record.hash,
                record.path))
        {
            cout << "Restore stopped after a failure.\n";
            return;
        }
    }

    cout << "\nCommit " << commitId
         << " restored successfully.\n";
}

void ShowDiff(const string &metadataPath)
{
    int oldCommitId, newCommitId;

    cout << "\nEnter older commit ID: ";
    if (!(cin >> oldCommitId))
    {
        cout << "Invalid commit ID.\n";
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        return;
    }

    cout << "Enter newer commit ID: ";
    if (!(cin >> newCommitId))
    {
        cout << "Invalid commit ID.\n";
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        return;
    }

    if (oldCommitId == newCommitId)
    {
        cout << "Cannot compare a commit with itself.\n";
        return;
    }

    Snapshot oldSnapshot;
    Snapshot newSnapshot;

    if (!CommitStorage::LoadCommitSnapshot(
            metadataPath, oldCommitId, oldSnapshot))
    {
        cout << "Could not load older commit.\n";
        return;
    }

    if (!CommitStorage::LoadCommitSnapshot(
            metadataPath, newCommitId, newSnapshot))
    {
        cout << "Could not load newer commit.\n";
        return;
    }

    vector<Change> changes =
        SnapshotComparator::Compare(oldSnapshot, newSnapshot);

    cout << "\n========== COMMIT DIFF ==========\n";
    cout << "Comparing Commit " << oldCommitId
         << " -> Commit " << newCommitId << "\n";

    if (changes.empty())
    {
        cout << "\nNo differences found.\n";
        return;
    }

    for (const Change &change : changes)
    {
        cout << ChangeTypeToString(change.type)
             << ": " << change.path << '\n';
    }

    cout << "\nTotal changed files: "
         << changes.size() << '\n';
}

void ShowLineDiff(const string &metadataPath)
{
    int oldCommitId, newCommitId;

    cout << "\nEnter older commit ID: ";
    if (!(cin >> oldCommitId))
    {
        cout << "Invalid commit ID.\n";
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        return;
    }

    cout << "Enter newer commit ID: ";
    if (!(cin >> newCommitId))
    {
        cout << "Invalid commit ID.\n";
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        return;
    }

    if (oldCommitId == newCommitId)
    {
        cout << "Cannot compare a commit with itself.\n";
        return;
    }

    Snapshot oldSnapshot;
    Snapshot newSnapshot;

    if (!CommitStorage::LoadCommitSnapshot(
            metadataPath, oldCommitId, oldSnapshot) ||
        !CommitStorage::LoadCommitSnapshot(
            metadataPath, newCommitId, newSnapshot))
    {
        cout << "Could not load commits.\n";
        return;
    }

    vector<Change> changes =
        SnapshotComparator::Compare(oldSnapshot, newSnapshot);

    if (changes.empty())
    {
        cout << "\nNo differences found.\n";
        return;
    }

    string oldTemp = metadataPath + "/diff_temp_old.txt";
    string newTemp = metadataPath + "/diff_temp_new.txt";

    cout << "\n========== LINE DIFF ==========\n";
    cout << "Commit " << oldCommitId
         << " -> " << newCommitId << "\n";

    int filesAdded = 0;
    int filesDeleted = 0;
    int filesModified = 0;

    int totalInsertions = 0;
    int totalDeletions = 0;

    for (const Change &change : changes)
    {
        const FileRecord *oldRecord = nullptr;
        const FileRecord *newRecord = nullptr;

        // Find file in older snapshot.
        for (const FileRecord &record : oldSnapshot.files)
        {
            if (record.path == change.path)
            {
                oldRecord = &record;
                break;
            }
        }

        // Find file in newer snapshot.
        for (const FileRecord &record : newSnapshot.files)
        {
            if (record.path == change.path)
            {
                newRecord = &record;
                break;
            }
        }

        // Prepare empty temporary files.
        {
            ofstream oldFile(oldTemp, ios::trunc);
            ofstream newFile(newTemp, ios::trunc);

            if (!oldFile || !newFile)
            {
                cout << "Could not create temporary files.\n";
                return;
            }
        }

        bool success = true;

        // Restore older file.
        if (oldRecord)
        {
            success = BlobStorage::RestoreFile(
                metadataPath,
                oldRecord->hash,
                oldTemp);
        }

        // Restore newer file.
        if (success && newRecord)
        {
            success = BlobStorage::RestoreFile(
                metadataPath,
                newRecord->hash,
                newTemp);
        }

        if (!success)
        {
            fs::remove(oldTemp);
            fs::remove(newTemp);

            cout << "Could not retrieve file contents.\n";
            return;
        }

        if (change.type == ADDED)
            filesAdded++;
        else if (change.type == DELETED)
            filesDeleted++;
        else if (change.type == MODIFIED)
            filesModified++;

        int fileInsertions = 0;
        int fileDeletions = 0;

        cout << "\n--------------------------------\n";

        if (change.type == ADDED)
            cout << "ADDED: " << change.path << "\n";
        else if (change.type == DELETED)
            cout << "DELETED: " << change.path << "\n";
        else
            cout << "MODIFIED: " << change.path << "\n";

        // Compare file contents.
        vector<DiffLine> diff =
            DiffEngine::Compare(oldTemp, newTemp);

        for (const DiffLine &line : diff)
        {
            if (line.type == LINE_ADDED)
            {
                cout << "+ [Line " << line.lineNumber << "] ";

                if (line.content.empty())
                    cout << "<>";
                else
                    cout << line.content;

                cout << '\n';
                fileInsertions++;
            }
            else if (line.type == LINE_REMOVED)
            {
                cout << "- [Line " << line.lineNumber << "] ";

                if (line.content.empty())
                    cout << "<>";
                else
                    cout << line.content;

                cout << '\n';
                fileDeletions++;
            }
        }

        // Update totals once per file.
        totalInsertions += fileInsertions;
        totalDeletions += fileDeletions;

        cout << "\nFile summary: +"
             << fileInsertions << " / -"
             << fileDeletions << '\n';

        fs::remove(oldTemp);
        fs::remove(newTemp);
    }

    cout << "\n========== DIFF SUMMARY ==========\n";

    cout << "Files changed: "
         << changes.size() << '\n';

    cout << "Files added: "
         << filesAdded << '\n';

    cout << "Files deleted: "
         << filesDeleted << '\n';

    cout << "Files modified: "
         << filesModified << '\n';

    cout << "Lines inserted: +"
         << totalInsertions << '\n';

    cout << "Lines deleted: -"
         << totalDeletions << '\n';

    cout << "==================================\n";
}

// Main program


int main(int argc,char *argv[])
{
    using namespace runtime;
    bool json=argc>1 && string(argv[argc-1])=="--json";
    if(json) --argc;
    ostringstream output,errors;
    auto out=cout.rdbuf(),err=cerr.rdbuf();
    if(json){cout.rdbuf(output.rdbuf());cerr.rdbuf(errors.rdbuf());}
    int result=1;
    try { result=CommandHandler::Execute(argc,argv); }
    catch(const exception &e){ cerr<<e.what()<<'\n'; }
    if(json){
        cout.rdbuf(out);cerr.rdbuf(err);
        cout<<"{\"success\":"<<(result?"false":"true")<<",\"command\":"<<quoteJson(argc>1?argv[1]:"")
            <<fields<<",\"output\":"<<quoteJson(output.str())<<",\"error\":"
            <<quoteJson(result&&errors.str().empty()?output.str():errors.str())<<",\"items\":[";
        for(size_t i=0;i<rows.size();++i) cout<<(i?",":"")<<rows[i];
        cout<<"]}\n";
    }
    return result;
}
