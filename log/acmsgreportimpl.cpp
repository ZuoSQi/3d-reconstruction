#include "acmsgreportimpl.h"
#include<QThread>
#include<QEvent>
#include<QTextBrowser>
#include<QApplication>
#include<QDateTime>
#include"acmsgreportimplevent.h"

// 构造函数：初始化消息报告对象
ACMsgReportImpl::ACMsgReportImpl(QTextBrowser * texbrowser)
    : m_pTexBrowser(texbrowser)
    , m_nEventType(-1)
    , m_uiThreadID(QThread::currentThreadId())
{
    m_nEventType = QEvent::registerEventType();
}

ACMsgReportImpl::~ACMsgReportImpl()
{

}

void ACMsgReportImpl::PrintWarning(const QString & msg)
{
    PrintMsg(MsgType_War, msg);
}

void ACMsgReportImpl::PrintError(const QString & msg)
{
    PrintMsg(MsgType_Err, msg);
}

void ACMsgReportImpl::PrintMsg(const QString  & msg)
{
    PrintMsg(MsgType_Msg, msg);
}

void ACMsgReportImpl::PrintOkMsg(const QString  & msg)
{
    PrintMsg(MsgType_Ok, msg);
}

void ACMsgReportImpl::MoveCursor()
{
    m_pTexBrowser->moveCursor(QTextCursor::End);
}

bool ACMsgReportImpl::event(QEvent * e)
{
    if (m_nEventType == e->type())
    {
        ACMsgReportImplEvent *pEvent = static_cast<ACMsgReportImplEvent *>(e);
        PrintMsg((MsgType)pEvent->m_nMsgType, pEvent->m_qstrMsg);
        return true;
    }
    return false;

}

void ACMsgReportImpl::PrintMsg(MsgType msgType, const QString & msg)
{
    Qt::HANDLE thid = QThread::currentThreadId();
    if (thid != m_uiThreadID)
    {
        ACMsgReportImplEvent *pEven = new ACMsgReportImplEvent((QEvent::Type)m_nEventType, msgType, msg);
        if (Q_NULLPTR != pEven)
        {
            qApp->postEvent(this, pEven);
        }
        return;
    }

    if (Q_NULLPTR != m_pTexBrowser)
    {

        QString qstrClr;
        QDateTime dateTime= QDateTime::currentDateTime();//获取系统当前的时间
        QString qstr,date;
        date= dateTime .toString("yyyy-MM-dd hh:mm:ss");//格式化时间

        switch (msgType)
        {
        case ACMsgReportImpl::MsgType_War:
            qstrClr = "#CC9900";
            break;
        case ACMsgReportImpl::MsgType_Err:
            qstrClr = "red";
            break;
        case ACMsgReportImpl::MsgType_Ok:
            qstrClr = "green";
            break;
        default:
            qstrClr = "black";
            break;
        }

        qstr = QString("<font color='%1'>").arg(qstrClr);
        qstr+="Log >>";
        qstr += date+":  ";
        qstr += msg;
        qstr += "</font>";
        m_pTexBrowser->append(qstr);
        MoveCursor();
    }
}
