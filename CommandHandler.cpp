#include "Recovery.h"
using namespace runtime;
#include "CommandHandler.h"
#include "Repository.h"
#include "Status.h"
#include "AuditLogger.h"
#include "StagingArea.h"
#include "BlobStorage.h"
#include "FileHasher.h"
#include "CommitStorage.h"
#include "Snapshot.h"
#include "FileRecord.h"
#include "SnapshotComparator.h"
#include "FileScanner.h"
#include "Change.h"
#include "DiffEngine.h"

#include <map>
#include <vector>
#include <iostream>
#include <filesystem>
#include <string>
#include <stdexcept>

using namespace std;

string FindRepository()
{
    filesystem::path currentPath = filesystem::current_path();

    while (true)
    {
        if (Repository::Exists(currentPath.string()))
        {
            return currentPath.string();
        }

        if (!currentPath.has_parent_path())
        {
            break;
        }

        filesystem::path parentPath = currentPath.parent_path();

        if (parentPath == currentPath)
        {
            break;
        }

        currentPath = parentPath;
    }

    return "";
}

bool CreateStagedCommit(
    const string &metadataPath,
    const string &message,
    const string &username)
{
    vector<FileRecord> stagedFiles =
        StagingArea::Load(metadataPath);

    if (stagedFiles.empty())
    {
        cout << "Nothing to commit. Staging area is empty.\n";
        return false;
    }

    // Load the previous commit
    Snapshot previousSnapshot;

    bool hasPreviousCommit =
        CommitStorage::LoadLatestCommitSnapshot(
            metadataPath, previousSnapshot);

    // Build the next snapshot from the previous commit
    map<string, string> committedFiles;

    if (hasPreviousCommit)
    {
        for (const auto &file : previousSnapshot.files)
            committedFiles[file.path] = file.hash;
    }

    // Apply staged changes
    for (const auto &file : stagedFiles)
    {
        if (file.hash == "DELETED")
        {
            committedFiles.erase(file.path);
            continue;
        }

        // Ensure the file still exists
        if (!filesystem::is_regular_file(file.path))
        {
            cout << "File no longer exists: "
                 << file.path << '\n';
            return false;
        }

        // Ensure the file has not changed since staging
        string currentHash = FileHasher::SHA256(file.path);

        if (currentHash != file.hash)
        {
            cout << "File changed after staging: "
                 << file.path << '\n';

            cout << "Run 'zgit add' again before committing.\n";
            return false;
        }

        // Store and validate the blob
        if (!BlobStorage::StoreFile(
                metadataPath, file.path, file.hash))
        {
            cout << "Failed to store file: "
                 << file.path << '\n';
            return false;
        }

        committedFiles[file.path] = file.hash;
    }

    // Construct final snapshot
    Snapshot newSnapshot;

    for (const auto &entry : committedFiles)
    {
        FileRecord record;
        record.path = entry.first;
        record.hash = entry.second;

        newSnapshot.files.push_back(record);
    }

    // Save commit
    bool success = CommitStorage::SaveCommit(
        metadataPath,
        newSnapshot,
        message,
        username);

    if (!success)
        return false;

    return true;
}

bool RestoreSelectedCommit(
    const string &projectPath,
    const string &metadataPath,
    int commitId,
    const string &username)
{
    Snapshot targetSnapshot;
    Snapshot latestSnapshot;

    // 1. Load selected commit
    if (!CommitStorage::LoadCommitSnapshot(
            metadataPath, commitId, targetSnapshot))
    {
        cout << "Could not load selected commit.\n";
        return false;
    }

    // 2. Validate all target blobs
    for (const FileRecord &record : targetSnapshot.files)
    {
        if (!BlobStorage::ValidateBlob(metadataPath, record.hash))
        {
            cout << "Restore cancelled: invalid or missing blob.\n";
            cout << "File: " << record.path << '\n';
            return false;
        }
    }

    // 3. Load current HEAD
    if (!CommitStorage::LoadLatestCommitSnapshot(
            metadataPath, latestSnapshot))
    {
        cout << "Could not load latest commit.\n";
        return false;
    }

    // 4. Refuse staged changes
    if (!StagingArea::Load(metadataPath).empty())
    {
        cout << "Restore cancelled: staging area is not empty.\n";
        cout << "Commit or clear staged changes first.\n";
        return false;
    }

    // 5. Scan working directory
    vector<string> currentFiles = FileScanner::Scan(projectPath);

    Snapshot currentTrackedSnapshot;

    for (const string &path : currentFiles)
    {
        string hash = FileHasher::SHA256(path);

        if (hash.empty())
        {
            cout << "Could not calculate file hash: "
                 << path << '\n';
            return false;
        }

        for (const FileRecord &tracked : latestSnapshot.files)
        {
            if (path == tracked.path)
            {
                FileRecord record;
                record.path = path;
                record.hash = hash;
                currentTrackedSnapshot.files.push_back(record);
                break;
            }
        }
    }

    // 6. Protect uncommitted tracked changes
    vector<Change> changes =
        SnapshotComparator::Compare(
            latestSnapshot, currentTrackedSnapshot);

    if (!changes.empty())
    {
        cout << "Restore cancelled: tracked files have changes.\n";
        cout << "Commit or preserve your work first.\n";
        return false;
    }

    // 7. Protect untracked files
    for (const FileRecord &target : targetSnapshot.files)
    {
        bool trackedByHead = false;

        for (const FileRecord &latest : latestSnapshot.files)
        {
            if (target.path == latest.path)
            {
                trackedByHead = true;
                break;
            }
        }

        if (!trackedByHead && filesystem::exists(target.path))
        {
            cout << "Restore cancelled: untracked file would be overwritten:\n";
            cout << target.path << '\n';
            return false;
        }
    }

    // 8. Confirmation
    cout << "\nYou are about to restore commit "
         << commitId << ".\n";
    cout << "Tracked files may be overwritten or deleted.\n";
    cout << "Continue? (y/n): ";

    string confirmation;
    getline(cin, confirmation);

    if (confirmation != "y" && confirmation != "Y")
    {
        cout << "Restore cancelled.\n";
        return false;
    }

    string tempRestorePath = metadataPath + "/restore_temp";
    string backupPath = metadataPath + "/restore_backup";

    // 9. Prepare restored files and backup current files
    try
    {
        writeText(fs::path(metadataPath)/"restore.pending",to_string(history(metadataPath))+" "+to_string(commitId));
        filesystem::create_directories(tempRestorePath);
        filesystem::create_directories(backupPath);

        // Prepare target commit files
        for (const FileRecord &record : targetSnapshot.files)
        {
            filesystem::path relativePath =
                filesystem::path(record.path).lexically_relative(filesystem::path(projectPath));

            if (relativePath.empty() ||
                relativePath.is_absolute() ||
                relativePath.string().find("..") == 0)
            {
                throw runtime_error(
                    "Invalid restore path: " + record.path);
            }

            filesystem::path tempFilePath =
                filesystem::path(tempRestorePath) / relativePath;

            if (!BlobStorage::RestoreFile(
                    metadataPath,
                    record.hash,
                    tempFilePath.string()))
            {
                throw runtime_error(
                    "Failed to prepare file: " + record.path);
            }

            if (FileHasher::SHA256(tempFilePath.string()) != record.hash)
            {
                throw runtime_error(
                    "Temporary file verification failed: " +
                    record.path);
            }
        }

        // Back up current HEAD files
        for (const FileRecord &record : latestSnapshot.files)
        {
            filesystem::path relativePath =
                filesystem::path(record.path).lexically_relative(filesystem::path(projectPath));

            if (relativePath.empty() ||
                relativePath.is_absolute() ||
                relativePath.string().find("..") == 0)
            {
                throw runtime_error(
                    "Invalid backup path: " + record.path);
            }

            filesystem::path backupFile =
                filesystem::path(backupPath) / relativePath;

            if (!filesystem::exists(record.path))
            {
                throw runtime_error(
                    "Current tracked file is missing: " + record.path);
            }

            filesystem::create_directories(
                backupFile.parent_path());

            filesystem::copy_file(
                record.path,
                backupFile,
                filesystem::copy_options::overwrite_existing);

            if (FileHasher::SHA256(backupFile.string()) != record.hash)
            {
                throw runtime_error(
                    "Backup verification failed: " + record.path);
            }
        }
    }
    catch (const exception &e)
    {
        fs::remove(fs::path(metadataPath)/"restore.pending");
        cout << "Restore preparation failed: "
             << e.what() << '\n';

        if (filesystem::exists(tempRestorePath))
            filesystem::remove_all(tempRestorePath);

        if (filesystem::exists(backupPath))
            filesystem::remove_all(backupPath);

        return false;
    }

    cout << "Restore files prepared and verified.\n";
    cout << "Current files backed up and verified.\n";

    // 10. Replace working files
    try
    {
        // Remove HEAD files absent from target commit
        for (const FileRecord &latest : latestSnapshot.files)
        {
            bool existsInTarget = false;

            for (const FileRecord &target : targetSnapshot.files)
            {
                if (latest.path == target.path)
                {
                    existsInTarget = true;
                    break;
                }
            }

            if (!existsInTarget)
            {
                if (!filesystem::remove(latest.path))
                {
                    throw runtime_error(
                        "Failed to remove file: " + latest.path);
                }
            }
        }

        // Copy prepared target files into project
        for (const FileRecord &record : targetSnapshot.files)
        {
            filesystem::path relativePath =
                filesystem::path(record.path).lexically_relative(filesystem::path(projectPath));

            filesystem::path preparedFile =
                filesystem::path(tempRestorePath) / relativePath;

            filesystem::create_directories(
                filesystem::path(record.path).parent_path());

            publish(preparedFile,record.path);
        }

        // Verify restored files
        for (const FileRecord &record : targetSnapshot.files)
        {
            if (FileHasher::SHA256(record.path) != record.hash)
            {
                throw runtime_error(
                    "Restored file verification failed: " +
                    record.path);
            }
        }
    }
    catch (const exception &e)
    {
        cout << "\nRestore replacement failed: "
             << e.what() << '\n';

        cout << "Attempting rollback...\n";

        bool rollbackSuccessful = true;

        try
        {
            // Remove files introduced by the target commit
            for (const FileRecord &target : targetSnapshot.files)
            {
                if (filesystem::exists(target.path))
                {
                    filesystem::remove(target.path);
                }
            }

            // Restore original HEAD files from backup
            for (const FileRecord &latest : latestSnapshot.files)
            {
                filesystem::path relativePath =
                    filesystem::path(latest.path).lexically_relative(filesystem::path(projectPath));

                filesystem::path backupFile =
                    filesystem::path(backupPath) / relativePath;

                if (!filesystem::exists(backupFile))
                {
                    throw runtime_error(
                        "Backup file missing: " + latest.path);
                }

                filesystem::create_directories(
                    filesystem::path(latest.path).parent_path());

                filesystem::copy_file(
                    backupFile,
                    latest.path,
                    filesystem::copy_options::overwrite_existing);

                if (FileHasher::SHA256(latest.path) != latest.hash)
                {
                    throw runtime_error(
                        "Rollback verification failed: " +
                        latest.path);
                }
            }
        }
        catch (const exception &rollbackError)
        {
            rollbackSuccessful = false;

            cout << "ROLLBACK FAILED: "
                 << rollbackError.what() << '\n';
        }

        if (rollbackSuccessful)
            cout << "Rollback completed. Original files restored.\n";
        else
            cout << "WARNING: Manual recovery may be required. "
                 << "Backup retained at: " << backupPath << '\n';

        if (filesystem::exists(tempRestorePath))
            filesystem::remove_all(tempRestorePath);

        if (rollbackSuccessful &&
            filesystem::exists(backupPath))
        {
            filesystem::remove_all(backupPath);
            fs::remove(fs::path(metadataPath)/"restore.pending");
        }

        return false;
    }

    // Publish exactly the selected snapshot, preserving unrelated files.
    require(CommitStorage::SaveCommit(metadataPath,targetSnapshot,
             "Restored commit #"+to_string(commitId),username),"Restore commit failed. Run zgit recover.");
    fs::remove_all(tempRestorePath);
    fs::remove_all(backupPath);
    fs::remove(fs::path(metadataPath)/"restore.pending");

    cout << "\nCommit " << commitId
         << " restored and committed successfully.\n";

    return true;
}

int CommandHandler::Execute(int argc, char *argv[])
{
    if (argc < 2)
    {
        cout << "Usage: zgit <command> [arguments]\n";
        cout << "Run 'zgit help' to see available commands.\n";
        return 1;
    }

    string command = argv[1];

    // HELP
    if (command == "help")
    {
        cout << "\nZGit - Offline Version Control System\n\n";
        cout << "Available commands:\n\n";
        cout << "  zgit init                  Initialize repository\n";
        cout << "  zgit status                Show working directory status\n";
        cout << "  zgit add <file|.>          Stage files\n";
        cout << "  zgit commit -m <message>   Create a commit\n";
        cout << "  zgit log                   Show commit history\n";
        cout << "  zgit show <id>             Show commit details\n";
        cout << "  zgit diff <old> <new>      Compare commits\n";
        cout << "  zgit diff                  Compare working files to HEAD\n";
        cout << "  zgit diff-lines <file>     Compare working file to HEAD\n";
        cout << "  zgit recover               Recover interrupted writes\n";
        cout << "  Append --json for structured output. Supply names and confirmations on stdin.\n";
        cout << "  zgit restore <id>          Restore a commit\n";
        cout << "  zgit check                 Check repository integrity\n";
        cout << "  zgit help                  Show this help\n";
        return 0;
    }

    // INIT
    if (command == "init")
    {
        string projectPath = filesystem::current_path().string();

        if (Repository::Exists(projectPath))
        {
            cout << "A ZGit repository already exists here.\n";
            return 1;
        }

        auto user=AuditLogger::GetUsername();
        if (Repository::Initialize(projectPath))
        {
            auto dir=Repository::GetMetadataPath(projectPath);
            Lock guard(dir);
            AuditLogger::Log(dir,"INIT",user,"Repository initialized",true);
            cout << "Initialized empty ZGit repository.\n";
            return 0;
        }

        cout << "Failed to initialize repository.\n";
        return 1;
    }

    // FIND REPOSITORY
    string projectPath = FindRepository();

    if (projectPath.empty())
    {
        cout << "Error: Not a ZGit repository.\n";
        cout << "Run 'zgit init' to initialize one.\n";
        return 1;
    }

    string metadataPath = Repository::GetMetadataPath(projectPath);

    fs::path dir=metadataPath;
    Lock guard(dir);
    if(command=="recover"){
        require(argc==2,"Usage: zgit recover");
        auto user=AuditLogger::GetUsername();
        try {recover(dir);}
        catch(...){AuditLogger::Log(metadataPath,"RECOVER",user,"Recovery",false);throw;}
        AuditLogger::Log(metadataPath,"RECOVER",user,"Recovery",true);
        cout<<"Recovery complete\n";
        return 0;
    }
    require(!interrupted(dir),"Interrupted operation detected. Run zgit recover.");
    int count=history(dir);
    StagingArea::Load(metadataPath);
    if(command=="check"){
        require(argc==2,"Usage: zgit check");
        check(dir,count);
        return 0;
    }
    if(command=="status"||command=="log") require(argc==2,"Unexpected arguments");
    // ADD
    if (command == "add")
    {
        if (argc != 3)
        {
            cout << "Usage: zgit add <file|.>\n";
            return 1;
        }

        string username = AuditLogger::GetUsername();
        string target = argv[2];

        bool success;
        try { success = StagingArea::Add(
            projectPath,
            metadataPath,
            target); }
        catch(...){AuditLogger::Log(metadataPath,"ADD",username,"Operation interrupted",false); throw;}

        AuditLogger::Log(
            metadataPath,
            "ADD",
            username,
            "Target: " + target,
            success);

        if (success)
        {
            cout << "Files staged successfully.\n";
            return 0;
        }

        cout << "Failed to stage files.\n";
        return 1;
    }

    // COMMIT
    if (command == "commit")
    {
        if (argc != 4 || string(argv[2]) != "-m")
        {
            cout << "Usage: zgit commit -m \"commit message\"\n";
            return 1;
        }

        string message = argv[3];

        if (message.empty() || message.find_first_of("\r\n")!=string::npos)
        {
            cout << "Commit message cannot be empty.\n";
            return 1;
        }

        string username = AuditLogger::GetUsername();

        bool success;
        try { success = CreateStagedCommit(
            metadataPath,
            message,
            username); }
        catch(...){AuditLogger::Log(metadataPath,"COMMIT",username,"Operation interrupted",false); throw;}

        AuditLogger::Log(
            metadataPath,
            "COMMIT",
            username,
            "Message: " + message,
            success);

        if (!success)
        {
            cout << "Commit failed.\n";
            return 1;
        }

        return 0;
    }
    // STATUS
    if (command == "status")
    {
        Status::Show(projectPath, metadataPath);
        return 0;
    }

    // LOG
    if (command == "log")
    {
        CommitStorage::ShowHistory(metadataPath);
        return 0;
    }

    // SHOW
    if (command == "show")
    {
        if (argc != 3)
        {
            cout << "Usage: zgit show <commit-id>\n";
            return 1;
        }

        int commitId;

        try
        {
            size_t pos = 0;
            commitId = stoi(argv[2], &pos);

            if (pos != string(argv[2]).size())
            {
                cout << "Invalid commit ID.\n";
                return 1;
            }
        }
        catch (...)
        {
            cout << "Invalid commit ID.\n";
            return 1;
        }

        Snapshot snapshot;

        if (!CommitStorage::LoadCommitSnapshot(
                metadataPath, commitId, snapshot))
        {
            return 1;
        }

        cout << "\n========== ZGIT COMMIT DETAILS ==========\n";
        cout << "Commit ID: " << commitId << '\n';
        cout << "Files: " << snapshot.files.size() << '\n';

        cout << "\nFiles in this commit:\n";

        for (const auto &file : snapshot.files)
        {
            row("path",file.path,",\"hash\":"+quoteJson(file.hash));
            cout << "\nFile: " << file.path << '\n';
            cout << "Hash: " << file.hash << '\n';
        }

        cout << "\n=========================================\n";

        return 0;
    }

    // DIFF
    if (command == "diff")
    {
        Snapshot oldSnapshot;
        Snapshot newSnapshot;

        if(argc==4){
            int a=number(argv[2]),b=number(argv[3]);
            require(CommitStorage::LoadCommitSnapshot(metadataPath,a,oldSnapshot) &&
                    CommitStorage::LoadCommitSnapshot(metadataPath,b,newSnapshot),"Cannot compare commits");
        }else{
        require(argc==2,"Usage: zgit diff [old new]");
        bool hasCommit =
            CommitStorage::LoadLatestCommitSnapshot(
                metadataPath, oldSnapshot);

        if (!hasCommit)
        {
            cout << "No valid previous commit found.\n";
            return 1;
        }

        // Scan current working directory
        vector<string> currentFiles =
            FileScanner::Scan(projectPath);

        for (const string &filePath : currentFiles)
        {
            string hash = FileHasher::SHA256(filePath);

            if (hash.empty())
            {
                cout << "Failed to calculate hash: "
                     << filePath << '\n';
                return 1;
            }

            FileRecord record;
            record.path = filePath;
            record.hash = hash;

            newSnapshot.files.push_back(record);
        }

        }
        vector<Change> changes =
            SnapshotComparator::Compare(
                oldSnapshot, newSnapshot);

        if (changes.empty())
        {
            cout << "No changes detected.\n";
            return 0;
        }

        cout << "\n========== ZGIT DIFF ==========\n";

        for (const Change &change : changes)
        {
            row("path",change.path,",\"type\":"+quoteJson(change.type==ADDED?"ADDED":change.type==MODIFIED?"MODIFIED":"DELETED"));
            switch (change.type)
            {
            case ADDED:
                cout << "ADDED:    ";
                break;

            case MODIFIED:
                cout << "MODIFIED: ";
                break;

            case DELETED:
                cout << "DELETED:  ";
                break;
            }

            cout << change.path << '\n';
        }

        cout << "===============================\n";

        return 0;
    }

    // DIFF-LINES
    if (command == "diff-lines")
    {
        if (argc != 3)
        {
            cout << "Usage: zgit diff-lines <file>\n";
            return 1;
        }

        filesystem::path filePath(argv[2]);

        if (filePath.is_relative())
            filePath = filesystem::path(projectPath) / filePath;

        filePath = filesystem::absolute(filePath).lexically_normal();

        string absoluteFilePath = filePath.string();

        Snapshot latestSnapshot;

        if (!CommitStorage::LoadLatestCommitSnapshot(
                metadataPath, latestSnapshot))
        {
            cout << "No valid previous commit found.\n";
            return 1;
        }

        string committedHash;

        for (const auto &record : latestSnapshot.files)
        {
            if (filesystem::absolute(record.path)
                    .lexically_normal()
                    .string() == absoluteFilePath)
            {
                committedHash = record.hash;
                break;
            }
        }

        if (committedHash.empty())
        {
            cout << "File is not present in the latest commit.\n";
            return 1;
        }

        if (!filesystem::is_regular_file(absoluteFilePath))
        {
            cout << "File does not exist in the working directory.\n";
            return 1;
        }

        string tempPath = metadataPath + "/diff_temp.txt";

        try
        {
            // Restore committed content to a temporary file
            if (!BlobStorage::RestoreFile(
                    metadataPath, committedHash, tempPath))
            {
                cout << "Failed to retrieve committed file content.\n";
                return 1;
            }

            vector<DiffLine> differences =
                DiffEngine::Compare(tempPath, absoluteFilePath);

            filesystem::remove(tempPath);

            bool hasChanges = false;

            cout << "\n========== ZGIT LINE DIFF ==========\n";
            cout << "File: " << absoluteFilePath << "\n\n";

            for (const auto &line : differences)
            {
                if (line.type == UNCHANGED)
                    continue;

                row("content",line.content,",\"line\":"+to_string(line.lineNumber)+",\"type\":"+quoteJson(line.type==LINE_REMOVED?"REMOVED":"ADDED"));
                hasChanges = true;

                if (line.type == LINE_REMOVED)
                    cout << "- " << line.content << '\n';
                else if (line.type == LINE_ADDED)
                    cout << "+ " << line.content << '\n';
            }

            if (!hasChanges)
                cout << "No line changes detected.\n";

            cout << "====================================\n";

            return 0;
        }
        catch (const exception &e)
        {
            if (filesystem::exists(tempPath))
                filesystem::remove(tempPath);

            cout << "Diff error: " << e.what() << '\n';
            return 1;
        }
    }

    // RESTORE
    if (command == "restore")
    {
        if (argc != 3)
        {
            cout << "Usage: zgit restore <commit-id>\n";
            return 1;
        }

        int commitId;

        try
        {
            size_t pos = 0;
            commitId = stoi(argv[2], &pos);

            if (pos != string(argv[2]).size() || commitId <= 0)
            {
                cout << "Invalid commit ID.\n";
                return 1;
            }
        }
        catch (...)
        {
            cout << "Invalid commit ID.\n";
            return 1;
        }

        string username = AuditLogger::GetUsername();

        bool success;
        try { success = RestoreSelectedCommit(
            projectPath,
            metadataPath,
            commitId,
            username); }
        catch(...){AuditLogger::Log(metadataPath,"RESTORE",username,"Operation interrupted",false); throw;}

        AuditLogger::Log(
            metadataPath,
            "RESTORE",
            username,
            "Commit ID: " + to_string(commitId),
            success);

        return success ? 0 : 1;
    }

    cout << "Repository found: " << projectPath << "\n";
    cout << "Command '" << command << "' is not implemented yet.\n";

    return 1;
}
