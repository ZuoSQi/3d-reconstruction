#include "patientmanager.h"
#include <QDir>
#include <QDebug>

bool PatientManager::loadPatient(const QString& patientFolderPath) {
    PatientData* patient = new PatientData();

    if(!patient->loadFromFolder(patientFolderPath)) {
        delete patient;
        return false;
    }

    // 如果已存在同名患者，先删除
    QString patientName = patient->name;
    if(patients.contains(patientName)) {
        delete patients[patientName];
    }

    patients[patientName] = patient;
    currentPatient = patient;

    emit currentPatientChanged(currentPatient);

    qDebug() << "成功加载患者:" << patientName;
    return true;
}

void PatientManager::setCurrentPatient(const QString& patientName) {
    if(patients.contains(patientName)) {
        currentPatient = patients[patientName];
        emit currentPatientChanged(currentPatient);
    }
}

int PatientManager::scanDatabase(const QString& dbPath) {
    databasePath = dbPath;
    QDir dir(dbPath);

    if(!dir.exists()) {
        qDebug() << "数据库路径不存在:" << dbPath;
        return 0;
    }

    // 获取所有子文件夹
    QStringList patientFolders = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);

    int loadedCount = 0;
    for(const QString& folderName : patientFolders) {
        QString patientPath = dbPath + "/" + folderName;
        if(loadPatient(patientPath)) {
            loadedCount++;
        }
    }

    qDebug() << "扫描完成，共加载" << loadedCount << "个患者";
    return loadedCount;
}

PatientData* PatientManager::createNewPatient(const QString& patientName,
                                              const QString& dbPath) {
    // 创建患者文件夹
    QString patientFolder = dbPath + "/" + patientName;
    QDir dir;

    if(!dir.mkpath(patientFolder)) {
        qDebug() << "无法创建患者文件夹:" << patientFolder;
        return nullptr;
    }

    // 创建子文件夹
    dir.mkpath(patientFolder + "/CT");
    dir.mkpath(patientFolder + "/STL");

    // 创建患者数据
    PatientData* patient = new PatientData();
    patient->name = patientName;
    patient->patientId = "P_" + patientName;
    patient->patientFolder = patientFolder;
    patient->ctFolder = "CT";
    patient->stlFolder = "STL";
    patient->createDate = QDateTime::currentDateTime();
    patient->lastModified = patient->createDate;

    // 保存JSON文件
    patient->jsonFilePath = patientFolder + "/patient_info.json";
    patient->saveToFile();

    // 添加到管理器
    patients[patientName] = patient;
    currentPatient = patient;

    emit currentPatientChanged(currentPatient);

    qDebug() << "创建新患者:" << patientName;
    return patient;
}

bool PatientManager::saveCurrentPatient() {
    if(currentPatient) {
        return currentPatient->saveToFile();
    }
    return false;
}

PatientData* PatientManager::getPatient(const QString& patientName) {
    if(patients.contains(patientName)) {
        return patients[patientName];
    }
    return nullptr;
}
