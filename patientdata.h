#ifndef PATIENTDATA_H
#define PATIENTDATA_H

#include <QString>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonArray>
#include <QVector>
#include <QColor>

// 地标点结构
struct Landmark {
    QString id;
    QString label;
    QVector<double> position;  // [x, y, z]
    QString description;
    QColor color;

    QJsonObject toJson() const {
        QJsonObject obj;
        obj["id"] = id;
        obj["label"] = label;
        QJsonArray posArray;
        for(double val : position) posArray.append(val);
        obj["position"] = posArray;
        obj["description"] = description;
        QJsonArray colorArray;
        colorArray.append(color.redF());
        colorArray.append(color.greenF());
        colorArray.append(color.blueF());
        obj["color"] = colorArray;
        return obj;
    }

    static Landmark fromJson(const QJsonObject& obj) {
        Landmark lm;
        lm.id = obj["id"].toString();
        lm.label = obj["label"].toString();
        lm.description = obj["description"].toString();

        QJsonArray posArray = obj["position"].toArray();
        for(int i = 0; i < posArray.size(); i++) {
            lm.position.append(posArray[i].toDouble());
        }

        QJsonArray colorArray = obj["color"].toArray();
        if(colorArray.size() == 3) {
            lm.color = QColor::fromRgbF(
                colorArray[0].toDouble(),
                colorArray[1].toDouble(),
                colorArray[2].toDouble()
                );
        }
        return lm;
    }
};

// 患者信息类
class PatientData {
public:
    // 基本信息
    QString name;
    QString patientId;
    int age;
    QString gender;
    QString diagnosis;
    QDateTime createDate;
    QDateTime lastModified;

    // 文件路径
    QString patientFolder;
    QString ctFolder;
    QString stlFolder;
    QString jsonFilePath;
    QString segmentationResult;

    // 地标点数据
    QVector<Landmark> landmarks;

    PatientData() : age(0) {}

    // 从文件夹加载患者数据
    bool loadFromFolder(const QString& folderPath);

    // 保存患者数据
    bool saveToFile();

    // 添加地标点
    void addLandmark(const Landmark& landmark);

    // 删除地标点
    void removeLandmark(const QString& landmarkId);

    // 获取CT文件夹完整路径
    QString getCtFolderPath() const {
        return patientFolder + "/" + ctFolder;
    }

    // 获取STL文件夹完整路径
    QString getStlFolderPath() const {
        return patientFolder + "/" + stlFolder;
    }

    // 检查数据有效性
    bool isValid() const {
        return !name.isEmpty() && !patientFolder.isEmpty();
    }

private:
    // 从JSON解析
    bool parseJson(const QJsonObject& json);

    // 转换为JSON
    QJsonObject toJson() const;
};

#endif // PATIENTDATA_H
