"""Add optional civil time boundaries to 1.0.9; retain date-only semantics."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
def edit(rel,fn):
    p=root/rel
    s=p.read_text(encoding="utf-8")
    def rep(a,b):
        nonlocal s
        if s.count(a)!=1:raise RuntimeError(f"{rel}: anchor {s.count(a)}: {a[:120]}")
        s=s.replace(a,b,1)
    def many(a,b):
        nonlocal s
        if a not in s:raise RuntimeError(f"{rel}: missing {a[:120]}")
        s=s.replace(a,b)
    fn(rep,many)
    p.write_text(s,encoding="utf-8")
def header(rep,many):
    rep("    static bool inValidity(const Record& record,const std::string& day);",'''    static bool validBoundary(const std::string& value);
    static bool validRange(const std::string& from,const std::string& until);
    static bool inValidity(const Record& record,const std::string& day,int minute=0);''')
edit("src/core/audio_catalog.hpp",header)
def core(rep,many):
    rep('''bool Catalog::inValidity(const Record& r,const std::string& day) {
    if(r.validFrom.empty()&&r.validUntil.empty())return true;
    if(day.empty()||!validDate(day))return false;
    return (r.validFrom.empty()||day>=r.validFrom)&&(r.validUntil.empty()||day<=r.validUntil);
}''','''bool Catalog::validBoundary(const std::string& v){
    if(v.size()!=16)return validDate(v);
    if(v[10]!='T'||v[13]!=':'||!validDate(v.substr(0,10)))return false;
    for(auto i:{11,12,14,15})if(v[i]<'0'||v[i]>'9')return false;
    return std::stoi(v.substr(11,2))<24&&std::stoi(v.substr(14,2))<60;
}
bool Catalog::validRange(const std::string& from,const std::string& until){
    if(!validBoundary(from)||!validBoundary(until))return false;
    if(from.empty()||until.empty())return true;
    const auto start=from.size()==10?from+"T00:00":from;
    return until.size()==10?start.substr(0,10)<=until:start<until;
}
bool Catalog::inValidity(const Record& r,const std::string& day,int minute) {
    if(r.validFrom.empty()&&r.validUntil.empty())return true;
    if(day.empty()||!validDate(day)||minute<0||minute>=1440)return false;
    const auto hh=minute/60,mm=minute%60;
    const auto stamp=day+"T"+(hh<10?"0":"")+std::to_string(hh)+":"+(mm<10?"0":"")+std::to_string(mm);
    return (r.validFrom.empty()||stamp>=r.validFrom)&&
        (r.validUntil.empty()||(r.validUntil.size()==10?day<=r.validUntil:stamp<r.validUntil));
}''')
    rep("if(!validDate(from)||!validDate(until)||(!from.empty()&&!until.empty()&&from>until)){","if(!validRange(from,until)){")
    rep('''    return writeAtomically(validityFile(path),"CATARINA_VIGENCIAS_V1",[&](std::ostream& out){''','''    const bool timed=std::any_of(records_.begin(),records_.end(),[](const auto& r){return r.validFrom.size()==16||r.validUntil.size()==16;});
    return writeAtomically(validityFile(path),timed?"CATARINA_VIGENCIAS_V2":"CATARINA_VIGENCIAS_V1",[&](std::ostream& out){''')
    rep('head!="CATARINA_VIGENCIAS_V1"','(head!="CATARINA_VIGENCIAS_V1"&&head!="CATARINA_VIGENCIAS_V2")')
    rep('''!safeValue(id)||!validDate(from)||!validDate(until)||
                (!from.empty()&&!until.empty()&&from>until)||''','''!safeValue(id)||!validRange(from,until)||
                (head=="CATARINA_VIGENCIAS_V1"&&(from.size()==16||until.size()==16))||''')
    many("Catalog::inValidity(r,block.date)","Catalog::inValidity(r,block.date,block.minuteOfDay)")
    many("Catalog::inValidity(*pinnedRecord,block.date)","Catalog::inValidity(*pinnedRecord,block.date,block.minuteOfDay)")
    rep('''    const auto validitySuffix=":DAY:"+block.date;''','''    // A cache may be reused only between consecutive validity boundaries.
    // No per-minute cache explosion for large untimed music folders.
    int boundary=0;
    for(const auto& r:catalog.records()){
        for(const auto* v:{&r.validFrom,&r.validUntil}){
            if(v->size()!=16||v->compare(0,10,block.date)!=0)continue;
            const int m=std::stoi(v->substr(11,2))*60+std::stoi(v->substr(14,2));
            if(m<=block.minuteOfDay)boundary=std::max(boundary,m);
        }
    }
    const auto validitySuffix=":DAY:"+block.date+":PERIOD:"+std::to_string(boundary);''')
edit("src/core/audio_catalog.cpp",core)
def stage(rep,many):
    rep("Catalog::inValidity(*record,block.date)","Catalog::inValidity(*record,block.date,block.minuteOfDay)")
edit("src/core/plan_staging.cpp",stage)
def ui(rep,many):
    rep("#include <QDateEdit>","#include <QDateEdit>\n#include <QTimeEdit>\n#include <QDateTime>")
    many("const auto today=QDate::currentDate().toString(Qt::ISODate).toStdString();","const auto now=QDateTime::currentDateTime();const auto today=now.date().toString(Qt::ISODate).toStdString();\n            const int minute=now.time().hour()*60+now.time().minute();")
    many("Catalog::inValidity(r,today)","Catalog::inValidity(r,today,minute)")
    rep('''        return iso.empty()?QString("Sem limite"):QDate::fromString(catarinaText(iso),Qt::ISODate).toString("dd/MM/yyyy");''','''        if(iso.empty())return QString("Sem limite");
        const auto day=QDate::fromString(catarinaText(iso.substr(0,10)),Qt::ISODate).toString("dd/MM/yyyy");
        return iso.size()==16?day+" "+catarinaText(iso.substr(11,5)):day;''')
    rep('''                if(!r.validFrom.empty()&&today<r.validFrom){period="AGENDADO";periodColor=QColor("#65b6f3");}
                else if(!r.validUntil.empty()&&today>r.validUntil){period="VENCIDO";periodColor=QColor("#ed9999");}
                else if(!r.validUntil.empty()&&QDate::currentDate().daysTo(QDate::fromString(catarinaText(r.validUntil),Qt::ISODate))<=7)''','''                const auto stamp=now.toString("yyyy-MM-dd'T'HH:mm").toStdString();
                if(!r.validFrom.empty()&&stamp<r.validFrom){period="AGENDADO";periodColor=QColor("#65b6f3");}
                else if(!Catalog::inValidity(r,today,minute)){period="VENCIDO";periodColor=QColor("#ed9999");}
                else if(!r.validUntil.empty()&&now.date().daysTo(QDate::fromString(catarinaText(r.validUntil.substr(0,10)),Qt::ISODate))<=7)''')
    rep('''Datas inclusivas. Deixe um dos limites desmarcado para não restringi-lo.''','''Sem horário: dia inteiro. Com horário: início inclusivo, fim exclusivo (às 12:00 já não entra no rodízio).''')
    rep('''auto* fromDate=new QDateEdit(&period);auto* untilDate=new QDateEdit(&period);''','''auto* fromDate=new QDateEdit(&period);auto* untilDate=new QDateEdit(&period);
        auto* useFromTime=new QCheckBox("Hora",&period);auto* useUntilTime=new QCheckBox("Hora",&period);
        auto* fromTime=new QTimeEdit(&period);auto* untilTime=new QTimeEdit(&period);
        fromTime->setDisplayFormat("HH:mm");untilTime->setDisplayFormat("HH:mm");
        fromTime->setTime(QTime(0,0));untilTime->setTime(QTime(12,0));
        if(!mixed&&firstFrom.size()==16){useFromTime->setChecked(true);fromTime->setTime(QTime::fromString(catarinaText(firstFrom.substr(11,5)),"HH:mm"));}
        if(!mixed&&firstUntil.size()==16){useUntilTime->setChecked(true);untilTime->setTime(QTime::fromString(catarinaText(firstUntil.substr(11,5)),"HH:mm"));}''')
    rep("QDate::fromString(catarinaText(iso),Qt::ISODate)","QDate::fromString(catarinaText(iso.substr(0,10)),Qt::ISODate)")
    rep('''dates->addWidget(useUntil,1,0);dates->addWidget(untilDate,1,1);layout->addLayout(dates);''','''dates->addWidget(useUntil,1,0);dates->addWidget(untilDate,1,1);
        dates->addWidget(useFromTime,0,2);dates->addWidget(fromTime,0,3);
        dates->addWidget(useUntilTime,1,2);dates->addWidget(untilTime,1,3);layout->addLayout(dates);
        auto boundary=[](QCheckBox* use,QDateEdit* day,QCheckBox* hour,QTimeEdit* clock){
            if(!use->isChecked())return std::string();
            auto value=day->date().toString(Qt::ISODate);
            if(hour->isChecked())value+="T"+clock->time().toString("HH:mm");
            return value.toStdString();
        };''')
    rep('''            const bool invalid=useFrom->isChecked()&&useUntil->isChecked()&&fromDate->date()>untilDate->date();''','''            useFromTime->setEnabled(useFrom->isChecked());useUntilTime->setEnabled(useUntil->isChecked());
            fromTime->setEnabled(useFrom->isChecked()&&useFromTime->isChecked());
            untilTime->setEnabled(useUntil->isChecked()&&useUntilTime->isChecked());
            const bool invalid=!Catalog::validRange(boundary(useFrom,fromDate,useFromTime,fromTime),boundary(useUntil,untilDate,useUntilTime,untilTime));''')
    rep("O início não pode ser posterior ao fim.","O término deve ser posterior ao início.")
    rep('''        QObject::connect(untilDate,&QDateEdit::dateChanged,&period,validate);''','''        QObject::connect(untilDate,&QDateEdit::dateChanged,&period,validate);
        QObject::connect(useFromTime,&QCheckBox::toggled,&period,validate);
        QObject::connect(useUntilTime,&QCheckBox::toggled,&period,validate);
        QObject::connect(fromTime,&QTimeEdit::timeChanged,&period,validate);
        QObject::connect(untilTime,&QTimeEdit::timeChanged,&period,validate);''')
    rep('''        const auto from=(!clearRequested&&useFrom->isChecked())?fromDate->date().toString(Qt::ISODate).toStdString():std::string();
        const auto until=(!clearRequested&&useUntil->isChecked())?untilDate->date().toString(Qt::ISODate).toStdString():std::string();''','''        const auto from=clearRequested?std::string():boundary(useFrom,fromDate,useFromTime,fromTime);
        const auto until=clearRequested?std::string():boundary(useUntil,untilDate,useUntilTime,untilTime);''')
    rep("period.resize(420,period.sizeHint().height())","period.resize(470,period.sizeHint().height())")
edit("src/ui/acervodialog.cpp",ui)
(root/"tests/validity_109_hours_tests.cpp").write_text(r'''#include "audio_catalog.hpp"
using namespace catarina::catalog;
int main(){
    Record r;r.validFrom="2026-12-07T08:30";r.validUntil="2026-12-21T12:00";
    if(!Catalog::validRange(r.validFrom,r.validUntil)||Catalog::validBoundary("2026-12-21T24:00")||Catalog::validBoundary("2026-12-21T12:60"))return 1;
    if(Catalog::inValidity(r,"2026-12-07",509)||!Catalog::inValidity(r,"2026-12-07",510))return 2;
    if(!Catalog::inValidity(r,"2026-12-21",719)||Catalog::inValidity(r,"2026-12-21",720))return 3;
    r.validUntil="2026-12-21";if(!Catalog::inValidity(r,"2026-12-21",1439)||Catalog::inValidity(r,"2026-12-22",0))return 4;
    if(Catalog::validRange("2026-12-21T12:00","2026-12-21T12:00")||!Catalog::validRange("2026-12-21T12:00","2026-12-21"))return 5;
    return 0;
}
''',encoding="utf-8")
with (root/"CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(catarina_validity_109_hours_tests tests/validity_109_hours_tests.cpp)\ntarget_link_libraries(catarina_validity_109_hours_tests PRIVATE catarina_core)\nadd_test(NAME Validity109Hours COMMAND catarina_validity_109_hours_tests)\n")
with (root/"LEIA_PRIMEIRO_1_0_9.md").open("a",encoding="utf-8") as f:
    f.write("\nHorário opcional por limite, em hora local: fim explícito exclusivo; sem horário, a data final inteira permanece válida. A seleção TXT considera o horário nominal do bloco. O formato V2 (quando há horários) não é lido pela 1.0.8; antes de testar, faça backup do arquivo .vigencias. Para retorno, restaurar o backup ou remover horários na 1.0.9. Validar execução real, atrasos, pré-carregamento e virada do dia fora do AR.\n")
print("Patch de horários 1.0.9 aplicado.")
