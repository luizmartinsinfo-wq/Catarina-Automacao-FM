#pragma once
#include <QColor>
#include "studiovisual.hpp"
#include <QSettings>
#include <QString>
#include <QVector>

namespace catarina::ui {
struct PaletteOption {
    const char* key;
    const char* label;
    const char* fallback;
};
// Explicit independent keys. No theme changes any audio/queue behavior.
inline const QVector<PaletteOption>& playlistPaletteOptions(){
    static const QVector<PaletteOption> colors{
        {"playlist/now_bg", "Fundo do AGORA", "#f07808"},
        {"playlist/now_text", "Letras do AGORA", "#ffffff"},
        {"playlist/now_border", "Borda do AGORA", "#ffa532"},
        {"playlist/now_progress", "Progresso do AGORA", "#ffe4a9"},
        {"playlist/next_bg", "Fundo do PRÓXIMO", "#0b9e4d"},
        {"playlist/next_text", "Letras do PRÓXIMO", "#ffffff"},
        {"playlist/next_border", "Borda do PRÓXIMO", "#57ec9b"},
        {"playlist/list_bg", "Fundo geral da lista", "#172433"},
        {"playlist/select_bg", "Linha selecionada", "#f6c445"},
        {"playlist/select_text", "Letra da seleção", "#16212b"},
        {"playlist/grade_header", "Faixa MUSICAL / GRADE", "#145a90"},
        {"playlist/grade_row_a", "GRADE — linha A", "#244363"},
        {"playlist/grade_row_b", "GRADE — linha B", "#1a3551"},
        {"playlist/grade_text", "Letra das músicas", "#edf4fc"},
        {"playlist/map_header", "Faixa COMERCIAL / MAPA", "#85501f"},
        {"playlist/map_row_a", "MAPA — linha A", "#422b20"},
        {"playlist/map_row_b", "MAPA — linha B", "#30231d"},
        {"playlist/map_text", "Letra dos comerciais", "#edf4fc"},
        {"playlist/history_header", "Faixa do histórico", "#232d38"},
        {"playlist/history_row_a", "Histórico — linha A", "#202b35"},
        {"playlist/history_row_b", "Histórico — linha B", "#1b2530"},
        {"playlist/history_text", "Letra do histórico", "#8796a5"},
        {"playlist/fixed_header", "Faixa do bloco FIXO", "#75452c"},
        {"playlist/block_text", "Letras das faixas de blocos", "#f4f6f8"},
        {"playlist/grade_outline", "Contorno da GRADE", "#438bd5"},
        {"playlist/map_outline", "Contorno do MAPA", "#b38a55"},
        {"playlist/jingle_bg", "Fundo das vinhetas", "#443457"},
        {"playlist/jingle_text", "Letra das vinhetas", "#e1c6ff"},
    };
    return colors;
}
inline QColor playlistColor(const QSettings& settings, const char* key, const char* fallback){
    // Existing background preference from older versions remains valid.
    const QString id=QString::fromLatin1(key);
    QString suggested=QString::fromLatin1(fallback);
    const auto t=catarina::visual::base(settings);
    if(catarina::visual::themeId(settings)!="original"){
        if(id=="playlist/list_bg")suggested=t.panel;
        else if(id=="playlist/grade_row_a"||id=="playlist/history_row_a")suggested=t.panel;
        else if(id=="playlist/grade_row_b"||id=="playlist/history_row_b")suggested=t.alternate;
        else if(id=="playlist/grade_text"||id=="playlist/history_text")suggested=t.text;
        else if(id=="playlist/grade_header"||id=="playlist/history_header")suggested=t.header;
        else if(id=="playlist/block_text")suggested=catarina::visual::foreground(t.header);
        else if(id=="playlist/map_row_a"||id=="playlist/map_row_b"){
            const QColor c(t.panel);suggested=c.lightness()>145?(id.endsWith("_a")?"#f3e5d3":"#ead9c4"):(id.endsWith("_a")?"#41342b":"#332922");
        }else if(id=="playlist/map_text")suggested=t.text;
        else if(id=="playlist/map_header"||id=="playlist/fixed_header")suggested=QColor(t.header).lightness()>145?"#d1b797":"#694d35";
    }
    const QString old=(id==QStringLiteral("playlist/list_bg"))
        ?settings.value(QStringLiteral("studio/playlist_cor"),suggested).toString()
        :suggested;
    const QColor result(settings.value(id,old).toString());
    return result.isValid()?result:QColor(QString::fromLatin1(fallback));
}
struct PlaylistPalette{
    QColor nowBg,nowText,nowBorder,nowProgress,nextBg,nextText,nextBorder;
    QColor listBg,selectBg,selectText;
    QColor gradeHeader,gradeA,gradeB,gradeText;
    QColor mapHeader,mapA,mapB,mapText;
    QColor historyHeader,historyA,historyB,historyText;
    QColor fixedHeader,blockText,gradeOutline,mapOutline,jingleBg,jingleText;
};
inline PlaylistPalette readPlaylistPalette(const QSettings& s){
    const auto& v=playlistPaletteOptions();
    auto get=[&](int i){return playlistColor(s,v[i].key,v[i].fallback);};
    return {get(0),get(1),get(2),get(3),get(4),get(5),get(6),
            get(7),get(8),get(9),get(10),get(11),get(12),get(13),
            get(14),get(15),get(16),get(17),get(18),get(19),get(20),get(21),
            get(22),get(23),get(24),get(25),get(26),get(27)};
}
} // namespace catarina::ui
