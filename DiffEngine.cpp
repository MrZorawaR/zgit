
    #include "DiffEngine.h"

    #include <fstream>
    #include <iostream>
    #include <vector>
    #include <algorithm>
    #include <stdexcept>

    using namespace std;


    vector<DiffLine> DiffEngine::Compare(
        const string &oldFilePath,
        const string &newFilePath)
    {
        vector<string> oldLines;
        vector<string> newLines;

        string line;
        ifstream oldFile(oldFilePath);
        ifstream newFile(newFilePath);

        if (!oldFile || !newFile)
            throw runtime_error("Unable to open files for comparison.");

        while (getline(oldFile, line))
            oldLines.push_back(line);

        while (getline(newFile, line))
            newLines.push_back(line);

        int m = oldLines.size();
        int n = newLines.size();

        vector<vector<int>> dp(
            m + 1, vector<int>(n + 1, 0));

        for (int i = m - 1; i >= 0; i--)
        {
            for (int j = n - 1; j >= 0; j--)
            {
                if (oldLines[i] == newLines[j])
                    dp[i][j] = 1 + dp[i + 1][j + 1];
                else
                    dp[i][j] = max(dp[i + 1][j], dp[i][j + 1]);
            }
        }

        vector<DiffLine> result;

        int i = 0;
        int j = 0;

        while (i < m && j < n)
        {
            if (oldLines[i] == newLines[j])
            {
                result.push_back({
                    UNCHANGED,
                    oldLines[i],
                    j + 1
                });

                i++;
                j++;
            }
            else if (dp[i + 1][j] >= dp[i][j + 1])
            {
                result.push_back({
                    LINE_REMOVED,
                    oldLines[i],
                    i + 1
                });

                i++;
            }
            else
            {
                result.push_back({
                    LINE_ADDED,
                    newLines[j],
                    j + 1
                });

                j++;
            }
        }

        while (i < m)
        {
            result.push_back({
                LINE_REMOVED,
                oldLines[i],
                i + 1
            });

            i++;
        }

        while (j < n)
        {
            result.push_back({
                LINE_ADDED,
                newLines[j],
                j + 1
            });

            j++;
        }

        return result;
    }

