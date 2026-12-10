#pragma once
#include "timeline.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace catarina::radio {
// Domingo=bit 0, segunda=bit 1, ..., sabado=bit 6.
struct Program {
    std::string code, name, bgFolder, horaVoiceCode, openingAudioPath;
    bool monitorPunctuality=true;
    int punctualityToleranceMinutes=2;
    int startMinute=0, endMinute=0; // [inicio, fim); iguais = horario vazio
    unsigned daysMask=127;
    int bgDb=-20, duckDb=8, introMs=2000, outroMs=2000;
    int attackMs=180, releaseMs=650, pauseMs=700;
    bool ducking=true, enabled=true;
    bool bgLoop=true;
};
struct ScheduledVoice {
    int day=0, month=0, minuteOfDay=0;
    char position='A';
    std::string filename;
};
struct VoiceFile {
    std::string path; // absoluto, canonico e estavel entre varreduras
    std::string filename;
};
struct ImportReport {
    int inserted=0, alreadyPresent=0, unassigned=0, protectedBlocks=0, conflicts=0;
    std::vector<std::string> insertedIds;
    std::vector<std::string> diagnostics;
};
std::optional<ScheduledVoice> parseScheduledFilename(const std::string& filename);
int weekday(const std::string& isoDate); // 0=domingo; -1 se invalida
bool covers(const Program& p,const std::string& isoDate,int minute);
const Program* findProgram(const std::vector<Program>& programs,
                           const std::string& isoDate,int minute);
bool overlapsWeekly(const Program& a,const Program& b);
std::string stableVoiceId(const std::string& isoDate,const std::string& canonicalPath);
// Apenas grade ja carregada. Nunca cria bloco, nunca move o cursor e nunca
// toca em bloco historico/NO AR. Respeita edicoes anteriores e IDs.
ImportReport insertScheduledVoices(Timeline& timeline,
                                    const std::vector<VoiceFile>& files,
                                    const std::string& today,
                                    const std::vector<std::string>& ignoredIds={});
} // namespace catarina::radio
