#pragma once
#include <QColor>
#include <QSettings>
#include <QString>
#include <algorithm>
namespace catarina::visual {
struct Theme { const char* bg; const char* panel; const char* header; const char* text; const char* muted; const char* border; const char* alternate; const char* selection; };
inline Theme theme(const QString& id){
    if(id=="grafite")return {"#242629","#303338","#41454b","#eeeeee","#b8bec6","#555b62","#383c40","#50647a"};
    if(id=="preto")return {"#090909","#151515","#252525","#f1f1f1","#bcbcbc","#414141","#202020","#38495b"};
    if(id=="cinza")return {"#d5d8dc","#eef0f3","#c5ccd4","#263341","#485766","#a3afbb","#e0e5ea","#acc8e2"};
    if(id=="branco")return {"#ffffff","#f4f6f8","#dfe8ef","#24374b","#4c6073","#aabcca","#e9eff4","#bddcf0"};
    if(id=="creme")return {"#eee5d6","#faf4e9","#ddcbb2","#554534","#6e5c48","#b9a58b","#f0e5d5","#d9c6a9"};
    return {"#151b24","#1b2430","#283e53","#e6ebf3","#9eb9d0","#334355","#222e3b","#315678"};
}
inline QString color(const QSettings& s,const QString& key,const QString& fallback){const QColor c(s.value(key,fallback).toString());return c.isValid()?c.name():fallback;}
inline QString themeId(const QSettings& s){return s.value("visual/tema","original").toString();}
inline Theme base(const QSettings& s){return theme(themeId(s));}
inline int number(const QSettings& s,const QString& key,int fallback,int lo,int hi){return std::clamp(s.value(key,fallback).toInt(),lo,hi);}
inline QString foreground(const QString& bg){return QColor(bg).lightness()>145?"#20252a":"#ffffff";}
}
