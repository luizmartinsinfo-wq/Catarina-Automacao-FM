#pragma once
#include <QByteArray>
#include <QString>
#include "timeline.hpp"
class QWidget;
// Editor separado do player: nao altera fluxo da playlist ou AR.
// Quando fornecido, o ID da placa AR fica bloqueado na pre-escuta.
bool showMarkerDialog(QWidget* parent,const QString& recordId,
                      const QString& title,const QString& localPath,
                      const QByteArray& forbiddenArDeviceId={},
                      catarina::ItemType type=catarina::ItemType::Other,const QString& category={});
