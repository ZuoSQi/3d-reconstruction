#ifndef PATIENTMANAGER_H
#define PATIENTMANAGER_H

#include <QObject>
#include <QMap>
#include <QString>
#include "patientdata.h"

// 患者管理器类 - 管理所有患者数据
class PatientManager : public QObject {
    Q_OBJECT

public:
    static PatientManager* instance() {
        static PatientManager manager;
        return &manager;
    }

    // 从文件夹加载患者
    bool loadPatient(const QString& patientFolderPath);

    // 获取当前患者
    PatientData* getCurrentPatient() {
        return currentPatient;
    }

    // 设置当前患者
    void setCurrentPatient(const QString& patientName);

    // 获取所有患者列表
    QStringList getPatientNames() const {
        return patients.keys();
    }

    // 扫描数据库文件夹，加载所有患者
    int scanDatabase(const QString& databasePath);

    // 创建新患者
    PatientData* createNewPatient(const QString& patientName,
                                  const QString& databasePath);

    // 保存当前患者数据
    bool saveCurrentPatient();

    // 获取患者数据
    PatientData* getPatient(const QString& patientName);

signals:
    // 当前患者改变信号
    void currentPatientChanged(PatientData* patient);

    // 患者数据更新信号
    void patientDataUpdated(const QString& patientName);

private:
    PatientManager() : currentPatient(nullptr) {}
    ~PatientManager() {
        qDeleteAll(patients);
    }

    QMap<QString, PatientData*> patients;
    PatientData* currentPatient;
    QString databasePath;
};

#endif // PATIENTMANAGER_H
