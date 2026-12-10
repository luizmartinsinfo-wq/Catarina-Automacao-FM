#pragma once
#include "latest_write_queue.hpp"
#include <QJsonObject>
#include <QJsonArray>
#include <QList>
#include <QString>
struct LegacyMirrorSnapshot{QString path,generation;QJsonObject contents;QList<QJsonArray> days{};};
struct LegacyMirrorResult{bool ok=false;QString error;double milliseconds=0;};
using LegacyMirrorQueue=catarina::LatestWriteQueue<LegacyMirrorSnapshot,LegacyMirrorResult>;
LegacyMirrorResult writeLegacyMirror(const LegacyMirrorSnapshot& snapshot);
