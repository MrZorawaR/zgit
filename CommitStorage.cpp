#include "FileHasher.h"
#include "Runtime.h"
using namespace runtime;
// CommitStorage.cpp
#include "CommitStorage.h"
#include "SnapshotStorage.h"
#include "BlobStorage.h"
#include "FileRecord.h"

#include <filesystem>
#include <fstream>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <vector>
#include <limits>

using namespace std;
namespace fs = std::filesystem;

bool CommitStorage::SaveCommit(
    const string &metadataPath,
    const Snapshot &snapshot,
    const string &message,
    const string &author)
{
    // 1. Create the commits directory
    fs::path commitsPath = fs::path(metadataPath) / "commits";

    try
    {
        fs::create_directories(commitsPath);
    }
    catch (const fs::filesystem_error &e)
    {
        cerr << "Error creating commits directory: "
             << e.what() << endl;
        return false;
    }

    int nextId=history(metadataPath)+1;
    fs::create_directories(fs::path(metadataPath)/"snapshots");
    // 3. Generate the current timestamp
    time_t now = time(nullptr);
    tm localTime{};

#ifdef _WIN32
    localtime_s(&localTime, &now);
#else
    localtime_r(&now, &localTime);
#endif

    stringstream timestampStream;
    timestampStream << put_time(
        &localTime, "%Y-%m-%d %H:%M:%S");

    string timestamp = timestampStream.str();

    auto pending=fs::path(metadataPath)/"commit.pending";
    auto dest=snap(metadataPath,nextId);
    auto tmp=dest.string()+".new";
    require(SnapshotStorage::Save(tmp,snapshot),"Cannot write snapshot");
    writeText(pending,to_string(nextId));
    publish(tmp,dest,false);
    writeText(meta(metadataPath,nextId),to_string(nextId)+"\n"+message+"\n"+author+"\n"+timestamp+"\n"+FileHasher::SHA256(dest.string())+"\n");
    writeText(fs::path(metadataPath)/"index.txt","");
    fs::remove(pending);
    fields=commitFields(nextId,message,author,timestamp);

    // 7. Display confirmation
    cout << "\nCommit created successfully!\n";
    cout << "Commit ID: " << nextId << '\n';
    cout << "Message: " << message << '\n';
    cout << "Author: " << author << '\n';
    cout << "Timestamp: " << timestamp << '\n';

    return true;
}

bool CommitStorage::LoadLatestCommitSnapshot(
    const string &metadataPath,
    Snapshot &snapshot)
{
    int id=history(metadataPath);
    if(!id) return false;
    require(LoadCommitSnapshot(metadataPath,id,snapshot),"Invalid latest commit");
    return true;
}

bool CommitStorage::LoadCommitSnapshot(
    const string& metadataPath,
    int commitId,
    Snapshot& snapshot)
{
    if (commitId <= 0)
    {
        cerr << "Invalid commit ID.\n";
        return false;
    }

    fs::path commitsPath =
        fs::path(metadataPath) / "commits";

    fs::path metadataFile =
        commitsPath / ("commit_" +
                       to_string(commitId) + ".meta");

    auto snapshotPath=runtime::snapshot(metadataPath,commitId);
    // Ensure this commit exists.
    if (!fs::is_regular_file(metadataFile) ||
        !fs::is_regular_file(snapshotPath))
    {
        cerr << "Commit " << commitId
             << " was not found or is incomplete.\n";
        return false;
    }

    ifstream metadata(metadataFile);
    string line;
    for(int i=0;i<4;++i) require(bool(getline(metadata,line)),"Incomplete metadata");
    if(getline(metadata,line))
        require(FileHasher::SHA256(snapshotPath.string())==line,"Snapshot checksum mismatch for commit "+to_string(commitId));
    // Load the snapshot.
    if (!SnapshotStorage::Load(
            snapshotPath.string(), snapshot))
    {
        cerr << "Failed to load commit "
             << commitId << " snapshot.\n";
        return false;
    }

    // Validate all blobs referenced by the snapshot.
    for (const FileRecord& record : snapshot.files)
    {
        safePath(fs::path(metadataPath).parent_path(),record.path);
        if (!BlobStorage::ValidateBlob(
                metadataPath, record.hash))
        {
            cerr << "Invalid or missing blob for file: "
                 << record.path << '\n';
            return false;
        }
    }

    return true;
}

bool CommitStorage::ShowHistory(const string &metadataPath)
{
    fs::path commitsPath = fs::path(metadataPath) / "commits";

    if (!fs::exists(commitsPath) ||
        !fs::is_directory(commitsPath))
    {
        cout << "No commit history found.\n";
        return false;
    }

    vector<Commit> commits;

    // Read every commit metadata file
    for (const auto &entry : fs::directory_iterator(commitsPath))
    {
        if (!entry.is_regular_file() ||
            entry.path().extension() != ".meta")
        {
            continue;
        }

        ifstream file(entry.path());

        if (!file.is_open())
            continue;

        int id;
        string message, author, timestamp;

        if (!(file >> id))
            continue;

        file.ignore(numeric_limits<streamsize>::max(), '\n');

        if (!getline(file, message) ||
            !getline(file, author) ||
            !getline(file, timestamp))
        {
            continue;
        }

        Commit commit(id, message, author, timestamp);
        commits.push_back(commit);
    }

    if (commits.empty())
    {
        cout << "No commits yet.\n";
        return true;
    }

    // Sort newest commit ID first
    sort(commits.begin(), commits.end(),
         [](const Commit &a, const Commit &b)
         {
             return a.getId() > b.getId();
         });

    cout << "\n========== ZGIT COMMIT HISTORY ==========\n";

    for (const Commit &commit : commits)
    {
        rows.push_back("{"+commitFields(commit.getId(),commit.getMessage(),commit.getAuthor(),commit.getTimestamp()).substr(1)+"}");
        cout << "\nCommit: " << commit.getId() << '\n';
        cout << "Message: " << commit.getMessage() << '\n';
        cout << "Author: " << commit.getAuthor() << '\n';
        cout << "Date: " << commit.getTimestamp() << '\n';
        cout << "-----------------------------------------\n";
    }

    return true;
}
