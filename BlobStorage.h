
#ifndef BLOBSTORAGE_H
#define BLOBSTORAGE_H

#include <string>
using namespace std;

class BlobStorage
{
public:
    static bool StoreFile(
        const string &metadataPath,
        const string &filePath,
        const string &hash);

    static bool ValidateBlob(
        const string &metadataPath,
        const string &hash);

    static bool RestoreFile(
        const string &metadataPath,
        const string &hash,
        const string &destinationPath);
};

#endif
