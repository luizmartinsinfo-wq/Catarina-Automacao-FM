#pragma once
#include "tts_refrain.hpp"
#include "refrain_audio.hpp"
#include <QJsonObject>
namespace catarina::ttsrefrain {
inline Command registeredCommand(const QJsonObject& command,const QJsonObject& program){
    auto manual=command.value("textoManual").toString().trimmed();
    auto text=manual.isEmpty()?program.value("prompt").toString()+"\n"+command.value("prompt").toString():manual;
    return parse(text.toUtf8().toStdString());
}
inline QString withoutCommand(const QString& text){
    auto cmd=parse(text.toUtf8().toStdString());
    return cmd.valid?QString::fromUtf8(cmd.speech.data(),qsizetype(cmd.speech.size())):text;
}
inline std::optional<RefrainRange> selectedRange(const QString& path,const Command& cmd){
    auto range=refrain::saved(path);if(!range)return {};
    if(cmd.seconds>0)range->endMs=std::min(range->endMs,range->startMs+std::int64_t(cmd.seconds)*1000);
    if(range->startMs<0||range->endMs<=range->startMs||range->endMs-range->startMs>60000)return {};
    return range;
}
inline QJsonObject binding(const Item& song,const Command& cmd,const QString& folder){
    auto path=QString::fromStdString(song.path);auto signature=refrain::stamp(path);auto range=selectedRange(path,cmd);
    if(signature.isEmpty()||!range)return {};
    auto clip=refrain::cachedResult(path,*range,folder);if(!clip)return {};
    return {{"itemId",QString::fromStdString(song.id)},{"path",path},{"stamp",signature},
        {"start",double(range->startMs)},{"end",double(range->endMs)},{"clip",clip->clip}};
}
}
