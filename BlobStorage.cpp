#include "Runtime.h"
#include "BlobStorage.h"
#include "FileHasher.h"
#include <stdexcept>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace std;
namespace fs = std::filesystem;

bool BlobStorage::StoreFile(
    const string &metadataPath,
    const string &filePath,
    const string &hash)
{
    try
    {
        if (hash.size() != 64)
        {
            cerr << "Invalid SHA-256 hash: " << hash << '\n';
            return false;
        }

        // Split the hash into a directory and filename.
        string folderName = hash.substr(0, 2);
        string blobName = hash.substr(2);

        fs::path blobDirectory =
            fs::path(metadataPath) / "objects" / folderName;

        fs::path blobPath = blobDirectory / blobName;

        // Reuse the blob if its content is already stored.
        if (fs::exists(blobPath))
        {
            if (ValidateBlob(metadataPath, hash))
                return true;

            cerr << "Existing blob is invalid: "
                 << blobPath.string() << '\n';

            return false;
        }

        fs::create_directories(blobDirectory);

        // Open the original file in binary mode.
        ifstream source(filePath, ios::binary);

        if (!source)
        {
            cerr << "Cannot read file: " << filePath << '\n';
            return false;
        }

        // Create the blob in binary mode.
        auto tmp=blobPath.string()+".new";
        ofstream destination(tmp, ios::binary);

        if (!destination)
        {
            cerr << "Cannot create blob: "
                 << blobPath.string() << '\n';
            return false;
        }

        if(source.peek()!=EOF) destination << source.rdbuf();

        destination.close();
        source.close();

        if (!destination)
        {
            cerr << "Failed to write blob: "
                 << blobPath.string() << '\n';

            fs::remove(tmp);
            return false;
        }

        runtime::require(FileHasher::SHA256(tmp)==hash,"Blob verification failed");
        runtime::publish(tmp,blobPath,false);
        cout << "Stored blob: " << hash << '\n';
        return true;
    }
    catch (const exception &e)
    {
        cerr << "Blob storage error: " << e.what() << '\n';
        return false;
    }
}

bool BlobStorage::ValidateBlob(
    const string &metadataPath,
    const string &hash)
{
    try
    {
        if (hash.size() != 64)
            return false;

        fs::path blobPath =
            fs::path(metadataPath) /
            "objects" /
            hash.substr(0, 2) /
            hash.substr(2);

        if (!fs::is_regular_file(blobPath))
            return false;

        string actualHash =
            FileHasher::SHA256(blobPath.string());

        return actualHash == hash;
    }
    catch (const exception &e)
    {
        cerr << "Blob validation error: "
             << e.what() << '\n';

        return false;
    }
}

bool BlobStorage::RestoreFile(
    const string &metadataPath,
    const string &hash,
    const string &destinationPath)
{
    try
    {
        // Never restore an unverified blob.
        if (!ValidateBlob(metadataPath, hash))
        {
            cerr << "Cannot restore: blob is missing or invalid.\n";
            return false;
        }

        fs::path blobPath =
            fs::path(metadataPath) /
            "objects" /
            hash.substr(0, 2) /
            hash.substr(2);

        fs::path destination(destinationPath);

        // Create destination parent directories if needed.
        if (destination.has_parent_path())
        {
            fs::create_directories(
                destination.parent_path());
        }

        // Write the original file contents.
        ifstream source(blobPath, ios::binary);

        if (!source)
        {
            cerr << "Cannot open blob for reading.\n";
            return false;
        }

        ofstream output(
            destination,
            ios::binary | ios::trunc);

        if (!output)
        {
            cerr << "Cannot open destination for writing: "
                 << destinationPath << '\n';
            return false;
        }

        if(source.peek()!=EOF) output << source.rdbuf();

        output.close();

        if (!output)
        {
            cerr << "Failed to restore file: "
                 << destinationPath << '\n';
            return false;
        }

        cout << "Restored: " << destinationPath << '\n';
        return true;
    }
    catch (const exception &e)
    {
        cerr << "Restore error: " << e.what() << '\n';
        return false;
    }
}
