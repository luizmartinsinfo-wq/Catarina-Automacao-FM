#include "audio_processing.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QSettings>
#include <iostream>
#include <cstdlib>
using namespace catarina;
static void check(bool ok,const char* why){if(!ok){std::cerr<<why<<"\n";std::exit(1);}}
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);QTemporaryDir tmp;check(tmp.isValid(),"temp dir");
 const QString folder=tmp.path()+"/Noticias", sub=folder+"/Sub";check(QDir().mkpath(sub),"mkdir");
 const QString a=folder+"/previsao.mp3",b=folder+"/outra.wav",c=sub+"/terceira.ogg";
 QSettings s(tmp.filePath("isolated.ini"),QSettings::IniFormat);
 const auto f=processing::folderKey(folder),g=processing::folderKey(sub),k=fileprefs::key(a);
 auto p=[&](const QString& x){return processing::profile(x,s);};
 s.setValue(f+"mode","gain");s.setValue(f+"gain_db",24);s.setValue(f+"force_files",true);
 check(p(a).active()&&p(a).gain==24&&p(b).gain==24&&p(c).gain==24,"folder and descendants");
 s.setValue(k+"gain_db",-12);s.setValue(k+"fx_mode","on");check(p(a).gain==24&&!p(a).normalize,"folder priority");
 s.setValue(k+"fx_mode","bypass");s.setValue(k+"volume_percent",0);
 check(p(a).bypass&&!p(a).active()&&p(a).gain==0&&processing::fallbackVolume(a,s)==100,"individual original wins and neutral output");
 check(processing::profile(a,s,true).folderWins,"UI recognizes locked folder while bypassed");
 check(processing::job(a,a,s).target.isEmpty(),"bypass cannot choose FX cache");
 check(p(b).gain==24,"other file still processed");
 s.remove(k+"fx_mode");s.remove(k+"gain_db");s.remove(k+"volume_percent");check(p(a).gain==24,"inherit again");
 s.setValue(k+"fx_mode","gain");s.setValue(k+"gain_db",18);
 s.setValue(f+"mode","off");check(p(a).bypass&&p(b).bypass&&processing::fallbackVolume(a,s)==100,"folder original overrides old individual");
 s.setValue(g+"mode","gain");s.setValue(g+"gain_db",6);check(p(c).gain==6&&!p(c).bypass,"own subfolder");
 s.setValue(f+"force_files",false);check(p(a).gain==18&&p(a).active()&&!p(b).active(),"folder off without priority preserves individual");
 s.setValue(k+"fx_mode","off");check(p(a).gain==18&&p(a).active()&&!p(a).normalize,"legacy off still direct gain");
 s.setValue(k+"fx_mode","bypass");check(!p(a).active(),"legacy gain ignored on explicit bypass");
 std::cout<<"Audio properties: 12 checks passed\n";return 0;
}
