#pragma once
#include "timeline.hpp"
#include <QString>
class QWidget;
void showGlobalMixDialog(QWidget* parent);
void showAudioMixDialog(QWidget* parent,const QString& recordId,
                        const QString& title,catarina::ItemType type);
