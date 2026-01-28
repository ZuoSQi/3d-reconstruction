#ifndef ACMSGREPORTIMPL_H
#define ACMSGREPORTIMPL_H
#include <QObject>
#include<QEvent>
#include"msgreport.h"

class  QTextBrowser;
class  QEvent;

// 消息报告实现类，用于在QTextBrowser中显示各类消息
// 继承QObject以支持Qt事件机制，继承ACMsgReport以实现消息报告接口
class ACMsgReportImpl : public QObject, public ACMsgReport
{
    Q_OBJECT
public:
    ACMsgReportImpl(QTextBrowser * texbrowser);
    ~ACMsgReportImpl();

    virtual void PrintWarning(const QString  & msg) override;
    virtual void PrintError(const QString  & msg) override;
    virtual void PrintMsg(const QString  & msg) override;
    virtual void PrintOkMsg(const QString  & msg) override;

    virtual bool event(QEvent * e) override;

private:
    void MoveCursor();
    enum MsgType
    {
        MsgType_War,
        MsgType_Err,
        MsgType_Msg,
        MsgType_Ok

    };

    void PrintMsg(MsgType msgType, const QString & msg);

private:
    const Qt::HANDLE m_uiThreadID;
    QTextBrowser *m_pTexBrowser;
    int m_nEventType;
};

#endif // ACMSGREPORTIMPL_H
