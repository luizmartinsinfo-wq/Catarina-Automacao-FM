#pragma once
#include <filesystem>
#include <string>
#include <QString>
#include <QByteArray>

class QWidget;

void showAcervoDialog(QWidget* parent,const QByteArray& forbiddenArDeviceId={});
std::filesystem::path catalogDataFile();
std::filesystem::path registeredFoldersFile();
std::filesystem::path fixedSelectionsFile();
std::filesystem::path catarinaPathFromQt(const QString& text);
QString catarinaText(const std::string& value);
