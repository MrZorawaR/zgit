
#include "AuditLogger.h"

#include <iostream>
#include <fstream>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

using namespace std;

// Generate automatic timestamp
string AuditLogger::GetCurrentTimestamp()
{
    auto now = chrono::system_clock::now();
    time_t currentTime = chrono::system_clock::to_time_t(now);

    tm localTime = *localtime(&currentTime);

    stringstream timestamp;

    timestamp << put_time(&localTime, "%Y-%m-%d %H:%M:%S");

    return timestamp.str();
}

// Ask for username
string AuditLogger::GetUsername()
{
    string username;

    while (true)
    {
        cout << "Enter your name: ";
        if(!getline(cin, username)) throw runtime_error("Username required");

        if (username.find_first_not_of(" \t")!=string::npos && username.find_first_of("|\r\n")==string::npos)
        {
            return username;
        }

        cout << "Name cannot be empty. Please try again.\n";
    }
}

// Append operation to audit log
void AuditLogger::Log(
    const string& metadataPath,
    const string& action,
    const string& username,
    const string& details,
    bool success
)
{
    string logPath = metadataPath + "/audit.log";

    ofstream logFile(logPath, ios::app);

    if (!logFile.is_open())
    {
        throw runtime_error("Cannot open audit log");
    }

    logFile
        << "[" << GetCurrentTimestamp() << "] "
        << "User: " << username
        << " | Action: " << action
        << " | Details: " << details
        << " | Status: " << (success ? "SUCCESS" : "FAILED")
        << "\n";

    logFile.close();
    if(!logFile) throw runtime_error("Audit write failed");
}
