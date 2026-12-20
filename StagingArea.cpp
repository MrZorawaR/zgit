#include "Runtime.h"

#include "StagingArea.h"

#include "FileScanner.h"
#include "FileHasher.h"
#include "CommitStorage.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <set>

using namespace std;
namespace fs = std::filesystem;

static const string DELETED_MARKER = "DELETED";

// Load staging index
vector<FileRecord> StagingArea::Load(const string& metadataPath)
{
    vector<FileRecord> files;

    string indexPath = metadataPath + "/index.txt";
    ifstream indexFile(indexPath);

    if (!indexFile.is_open() && fs::exists(indexPath)) throw runtime_error("Unreadable index");
    set<string> seen;
    if (!indexFile.is_open())
        return files;

    string line;

    while (getline(indexFile, line))
    {
        size_t separator = line.find('|');

        if (separator == string::npos)
            throw runtime_error("Malformed staging record");

        FileRecord record;
        record.path = line.substr(0, separator);
        record.hash = line.substr(separator + 1);

        runtime::safePath(fs::path(metadataPath).parent_path(),record.path);
        runtime::require(seen.insert(record.path).second && (record.hash=="DELETED"||runtime::hashValid(record.hash)),"Invalid staging entry");
        files.push_back(record);
    }

    return files;
}

// Stage files, modifications and deletions
bool StagingArea::Add(
    const string& projectPath,
    const string& metadataPath,
    const string& filePath
)
{
    map<string, string> stagedFiles;

    for (const auto& record : Load(metadataPath))
        stagedFiles[record.path] = record.hash;

    set<string> selectedFiles;

    string rootPath = fs::absolute(projectPath).lexically_normal().string();

    // Add all files
    if (filePath == ".")
    {
        vector<string> currentFiles = FileScanner::Scan(projectPath);

        for (const string& file : currentFiles)
            selectedFiles.insert(fs::absolute(file).lexically_normal().string());

        // Find deleted files from latest commit
        Snapshot latestSnapshot;

        if (CommitStorage::LoadLatestCommitSnapshot(metadataPath, latestSnapshot))
        {
            for (const auto& record : latestSnapshot.files)
            {
                string oldPath = record.path;

                if (selectedFiles.find(oldPath) == selectedFiles.end())
                    stagedFiles[oldPath] = DELETED_MARKER;
            }
        }
    }
    else
    {
        fs::path requestedPath = fs::path(filePath);

        if (requestedPath.is_relative())
            requestedPath = fs::path(projectPath) / requestedPath;

        requestedPath = fs::absolute(requestedPath).lexically_normal();

        string absolutePath = requestedPath.string();

        if (absolutePath.compare(0, rootPath.size(), rootPath) != 0 ||
            absolutePath.size() <= rootPath.size() ||
            absolutePath[rootPath.size()] != fs::path::preferred_separator)
        {
            return false;
        }

        if (fs::exists(requestedPath) && fs::is_regular_file(requestedPath))
        {
            selectedFiles.insert(absolutePath);
        }
        else
        {
            Snapshot latestSnapshot;

            if (!CommitStorage::LoadLatestCommitSnapshot(metadataPath, latestSnapshot))
                return false;

            bool tracked = false;

            for (const auto& record : latestSnapshot.files)
            {
                if (fs::absolute(record.path).lexically_normal().string() == absolutePath)
                {
                    tracked = true;
                    break;
                }
            }

            if (!tracked)
                return false;

            stagedFiles[absolutePath] = DELETED_MARKER;
        }
    }

    // Hash selected existing files
    for (const string& file : selectedFiles)
    {
        runtime::safePath(projectPath,file);
        string hash = FileHasher::SHA256(file);

        if (hash.empty())
            return false;

        stagedFiles[file] = hash;
    }

    // Save index
    string indexPath = metadataPath + "/index.txt";

    ostringstream out;
    for(const auto &entry:stagedFiles) out<<entry.first<<"|"<<entry.second<<"\n";
    runtime::writeText(indexPath,out.str());
    return true;
}

// Clear staging index
bool StagingArea::Clear(const string& metadataPath)
{
    string indexPath = metadataPath + "/index.txt";

    runtime::writeText(indexPath,"");
    return true;
}
