
#ifndef COMMIT_H
#define COMMIT_H

#include <string>

using namespace std;

class Commit
{
private:
    int id;
    string message;
    string author;
    string timestamp;

public:
    Commit(int id, string message, string author, string timestamp)
    {
        this->id = id;
        this->message = message;
        this->author = author;
        this->timestamp = timestamp;
    }

    int getId() const
    {
        return id;
    }

    string getMessage() const
    {
        return message;
    }

    string getAuthor() const
    {
        return author;
    }

    string getTimestamp() const
    {
        return timestamp;
    }
};

#endif
