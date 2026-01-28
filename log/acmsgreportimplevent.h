#ifndef ACMSGREPORTIMPLEVENT_H
#define ACMSGREPORTIMPLEVENT_H
#include<QString>
#include<QEvent>


class ACMsgReportImplEvent : public QEvent
{
public:
    int m_nMsgType;
    QString m_qstrMsg;

public:
    ACMsgReportImplEvent(QEvent::Type eventType, int msgType, const QString & msg);
    ~ACMsgReportImplEvent();
};

ACMsgReportImplEvent::ACMsgReportImplEvent(QEvent::Type eventType, int msgType, const QString & msg)
    : QEvent(eventType)
    , m_nMsgType(msgType)
    , m_qstrMsg(msg)
{}

ACMsgReportImplEvent::~ACMsgReportImplEvent()
{}


#endif // ACMSGREPORTIMPLEVENT_H
