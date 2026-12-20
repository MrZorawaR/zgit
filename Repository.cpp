#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "Repository.h"

std::string Repository::GetMetadataPath(const std::string& projectPath)
{
    return projectPath + "\\.ivcs";
}

bool Repository::Exists(const std::string& projectPath)
{
    std::string metadataPath = GetMetadataPath(projectPath);

    DWORD attributes = GetFileAttributesA(metadataPath.c_str());

    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

bool Repository::Initialize(const std::string& projectPath)
{
    DWORD attributes = GetFileAttributesA(projectPath.c_str());

    if (attributes == INVALID_FILE_ATTRIBUTES ||
        (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
    {
        return false;
    }

    if (Exists(projectPath))
    {
        return true;
    }

    std::string metadataPath = GetMetadataPath(projectPath);

    return CreateDirectoryA(metadataPath.c_str(), NULL) != 0;
}
