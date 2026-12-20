
#include "FileScanner.h"

#include <filesystem>

using namespace std;
namespace fs = std::filesystem;

vector<string> FileScanner::Scan(const string& projectPath)
{
    vector<string> files;

    if (!fs::exists(projectPath) || !fs::is_directory(projectPath))
    {
        return files;
    }

    for (auto it = fs::recursive_directory_iterator(projectPath);
         it != fs::recursive_directory_iterator();
         ++it)
    {
        if (it->is_directory() &&
            it->path().filename() == ".ivcs")
        {
            it.disable_recursion_pending();
            continue;
        }

        if (it->is_regular_file())
        {
            files.push_back(it->path().string());
        }
    }

    return files;
}
