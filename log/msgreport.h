#ifndef MSGREPORT_H
#define MSGREPORT_H

#include <QString>

class ACMsgReport
{
public:
    virtual ~ACMsgReport(){}

    virtual void PrintWarning(const QString  & msg) = 0;
    virtual void PrintError(const QString  & msg) = 0;
    virtual void PrintMsg(const QString  & msg) = 0;
    virtual void PrintOkMsg(const QString  & msg) = 0;

};

#endif // MSGREPORT_H
