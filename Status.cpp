#include "Runtime.h"

#include "Status.h"

#include "FileScanner.h"
#include "FileHasher.h"
#include "CommitStorage.h"
#include "StagingArea.h"

#include <iostream>
#include <map>
#include <set>

using namespace std;

void Status::Show(
    const string& projectPath,
    const string& metadataPath)
{
    Snapshot lastCommit;

    bool hasCommit =
        CommitStorage::LoadLatestCommitSnapshot(
            metadataPath, lastCommit
        );

    // HEAD files
    map<string, string> headFiles;

    if (hasCommit)
    {
        for (const auto& file : lastCommit.files)
            headFiles[file.path] = file.hash;
    }

    // Staged files
    map<string, string> stagedFiles;

    for (const auto& file : StagingArea::Load(metadataPath))
        stagedFiles[file.path] = file.hash;

    // Current working directory files
    map<string, string> currentFiles;

    vector<string> scannedFiles = FileScanner::Scan(projectPath);

    for (const string& path : scannedFiles)
    {
        string hash = FileHasher::SHA256(path);

        if (!hash.empty())
            currentFiles[path] = hash;
    }

    vector<string> stagedChanges;
    vector<string> unstagedChanges;
    vector<string> untrackedFiles;

    // Compare staging area against HEAD
    for (const auto& entry : stagedFiles)
    {
        string path = entry.first;
        string stagedHash = entry.second;

        auto head = headFiles.find(path);

        if (stagedHash == "DELETED")
        {
            if (head != headFiles.end())
                stagedChanges.push_back("DELETED: " + path);
        }
        else if (head == headFiles.end())
        {
            stagedChanges.push_back("NEW FILE: " + path);
        }
        else if (head->second != stagedHash)
        {
            stagedChanges.push_back("MODIFIED: " + path);
        }
    }

    // Compare working directory against staging area / HEAD
    for (const auto& entry : currentFiles)
    {
        string path = entry.first;
        string currentHash = entry.second;

        auto staged = stagedFiles.find(path);
        auto head = headFiles.find(path);

        if (staged != stagedFiles.end())
        {
            if (staged->second == "DELETED")
            {
                unstagedChanges.push_back("RECREATED: " + path);
            }
            else if (staged->second != currentHash)
            {
                unstagedChanges.push_back("MODIFIED: " + path);
            }
        }
        else if (head != headFiles.end())
        {
            if (head->second != currentHash)
                unstagedChanges.push_back("MODIFIED: " + path);
        }
        else
        {
            untrackedFiles.push_back(path);
        }
    }

    // Detect unstaged deletions
    for (const auto& entry : headFiles)
    {
        string path = entry.first;

        if (currentFiles.find(path) == currentFiles.end() &&
            stagedFiles.find(path) == stagedFiles.end())
        {
            unstagedChanges.push_back("DELETED: " + path);
        }
    }

    for(auto &change:stagedChanges) runtime::row("staged",change);
    for(auto &change:unstagedChanges) runtime::row("unstaged",change);
    for(auto &path:untrackedFiles) runtime::row("untracked",path);
    cout << "\n========== ZGIT STATUS ==========\n";

    cout << "\nStaged changes:\n";

    if (stagedChanges.empty())
        cout << "  No staged changes.\n";
    else
        for (const string& change : stagedChanges)
            cout << "  " << change << '\n';

    cout << "\nUnstaged changes:\n";

    if (unstagedChanges.empty())
        cout << "  No unstaged changes.\n";
    else
        for (const string& change : unstagedChanges)
            cout << "  " << change << '\n';

    cout << "\nUntracked files:\n";

    if (untrackedFiles.empty())
        cout << "  No untracked files.\n";
    else
        for (const string& file : untrackedFiles)
            cout << "  " << file << '\n';

    cout << "\n=================================\n";
}
