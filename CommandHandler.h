
#ifndef COMMANDHANDLER_H
#define COMMANDHANDLER_H

#include <string>

using namespace std;

class CommandHandler
{
public:
    static int Execute(int argc, char* argv[]);
};

#endif
