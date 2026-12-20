
#ifndef AUDITLOGGER_H
#define AUDITLOGGER_H

#include <string>

using namespace std;

class AuditLogger
{
public:
    static string GetCurrentTimestamp();

    static string GetUsername();

    static void Log(
        const string& metadataPath,
        const string& action,
        const string& username,
        const string& details,
        bool success
    );
};

#endif
