#include "patientdata.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDir>
#include <QDebug>

bool PatientData::loadFromFolder(const QString& folderPath) {
    patientFolder = folderPath;

    // 检查文件夹是否存在
    QDir dir(folderPath);
    if(!dir.exists()) {
        qDebug() << "患者文件夹不存在:" << folderPath;
        return false;
    }

    // 从文件夹名获取患者名字
    name = dir.dirName();

    // 查找JSON文件
    jsonFilePath = folderPath + "/patient_info.json";
    QFile jsonFile(jsonFilePath);

    if(!jsonFile.exists()) {
        qDebug() << "未找到patient_info.json，将创建新文件";
        // 设置默认值
        patientId = "P_" + name;
        age = 0;
        gender = "未知";
        createDate = QDateTime::currentDateTime();
        lastModified = createDate;
        ctFolder = "CT";
        stlFolder = "STL";
        return true;
    }

    // 读取JSON文件
    if(!jsonFile.open(QIODevice::ReadOnly)) {
        qDebug() << "无法打开JSON文件:" << jsonFilePath;
        return false;
    }

    QByteArray jsonData = jsonFile.readAll();
    jsonFile.close();

    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if(doc.isNull() || !doc.isObject()) {
        qDebug() << "JSON格式错误";
        return false;
    }

    return parseJson(doc.object());
}

bool PatientData::parseJson(const QJsonObject& json) {
    // 解析患者基本信息
    if(json.contains("patientInfo")) {
        QJsonObject info = json["patientInfo"].toObject();
        name = info["name"].toString();
        patientId = info["id"].toString();
        age = info["age"].toInt();
        gender = info["gender"].toString();
        diagnosis = info["diagnosis"].toString();

        QString createDateStr = info["createDate"].toString();
        createDate = QDateTime::fromString(createDateStr, "yyyy-MM-dd");

        QString modifiedStr = info["lastModified"].toString();
        lastModified = QDateTime::fromString(modifiedStr, "yyyy-MM-dd");
    }

    // 解析文件路径
    if(json.contains("files")) {
        QJsonObject files = json["files"].toObject();
        ctFolder = files["ctFolder"].toString("CT");
        stlFolder = files["stlFolder"].toString("STL");
        segmentationResult = files["segmentationResult"].toString();
    }

    // 解析地标点
    landmarks.clear();
    if(json.contains("landmarks")) {
        QJsonArray landmarksArray = json["landmarks"].toArray();
        for(int i = 0; i < landmarksArray.size(); i++) {
            Landmark lm = Landmark::fromJson(landmarksArray[i].toObject());
            landmarks.append(lm);
        }
    }

    return true;
}

QJsonObject PatientData::toJson() const {
    QJsonObject root;

    // 患者信息
    QJsonObject info;
    info["name"] = name;
    info["id"] = patientId;
    info["age"] = age;
    info["gender"] = gender;
    info["diagnosis"] = diagnosis;
    info["createDate"] = createDate.toString("yyyy-MM-dd");
    info["lastModified"] = QDateTime::currentDateTime().toString("yyyy-MM-dd");
    root["patientInfo"] = info;

    // 文件信息
    QJsonObject files;
    files["ctFolder"] = ctFolder;
    files["stlFolder"] = stlFolder;
    files["segmentationResult"] = segmentationResult;
    root["files"] = files;

    // 地标点
    QJsonArray landmarksArray;
    for(const Landmark& lm : landmarks) {
        landmarksArray.append(lm.toJson());
    }
    root["landmarks"] = landmarksArray;

    return root;
}

bool PatientData::saveToFile() {
    if(jsonFilePath.isEmpty()) {
        jsonFilePath = patientFolder + "/patient_info.json";
    }

    QFile file(jsonFilePath);
    if(!file.open(QIODevice::WriteOnly)) {
        qDebug() << "无法保存文件:" << jsonFilePath;
        return false;
    }

    QJsonDocument doc(toJson());
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();

    qDebug() << "患者数据已保存:" << jsonFilePath;
    return true;
}

void PatientData::addLandmark(const Landmark& landmark) {
    // 检查是否已存在相同ID
    for(int i = 0; i < landmarks.size(); i++) {
        if(landmarks[i].id == landmark.id) {
            landmarks[i] = landmark; // 更新
            return;
        }
    }
    landmarks.append(landmark);
}

void PatientData::removeLandmark(const QString& landmarkId) {
    for(int i = 0; i < landmarks.size(); i++) {
        if(landmarks[i].id == landmarkId) {
            landmarks.remove(i);
            break;
        }
    }
}
