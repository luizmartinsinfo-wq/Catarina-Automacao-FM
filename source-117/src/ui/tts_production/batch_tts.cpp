#include "../weather_prompt.hpp"
#include "batch_tts.h"
#include "station_tokens.hpp"
#include "interpretacao.h"
#include "horacerta.h"
#include "tts_content_policy.hpp"
#include "tts_voice_fx.hpp"
#include "../tts_refrain_context.hpp"
#include <QtCore>
#include <QtNetwork>
#include <QtEndian>
#include <QFileInfo>
#include <QSaveFile>
#include <QTextStream>
#include <cstdio>
#include <cstring>
#ifdef Q_OS_WIN
#include <windows.h>
#include <wincred.h>
#endif

namespace {
QJsonObject findId(const QJsonArray& arr,const QString& id){
    for(const auto& v:arr){const auto o=v.toObject();if(o.value("id").toString()==id)return o;}
    return {};
}
QByteArray googleCredential(){
#ifdef Q_OS_WIN
    PCREDENTIALW c=nullptr;
    if(CredReadW(L"CATARINA_TTS_GOOGLE_API",CRED_TYPE_GENERIC,0,&c)&&c){
        QByteArray r(reinterpret_cast<const char*>(c->CredentialBlob),int(c->CredentialBlobSize));
        CredFree(c);return r;
    }
#endif
    return {};
}
QJsonObject readObject(const QString& path,QString& error){
    QFile f(path);QFileInfo info(f);
    if(!info.isFile()||info.isSymLink()||info.size()>4*1024*1024){error="Arquivo JSON ausente ou invalido: "+path;return {};}
    if(!f.open(QIODevice::ReadOnly)){error=f.errorString();return {};}
    QJsonParseError p;const auto doc=QJsonDocument::fromJson(f.readAll(),&p);
    if(p.error!=QJsonParseError::NoError||!doc.isObject()){error="JSON invalido: "+p.errorString();return {};}
    return doc.object();
}
QString findText(const QJsonValue& v){
    if(v.isObject()){
        const auto o=v.toObject();
        if(o.value("text").isString())return o.value("text").toString();
        for(auto it=o.begin();it!=o.end();++it){
            if(it.key()=="thought"||it.key()=="reasoning")continue;
            const auto t=findText(it.value());if(!t.isEmpty())return t;
        }
    }else if(v.isArray())for(const auto& e:v.toArray()){
        const auto t=findText(e);if(!t.isEmpty())return t;
    }
    return {};
}
QJsonObject requestJson(const QUrl& uri,const QJsonObject& body,const QByteArray& key,QString& error){
    QNetworkAccessManager manager;
    QNetworkRequest req(uri);
    req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    req.setRawHeader("x-goog-api-key",key);
    req.setTransferTimeout(150000);
    QNetworkReply* reply=manager.post(req,QJsonDocument(body).toJson(QJsonDocument::Compact));
    QEventLoop loop;
    QTimer timeout;timeout.setSingleShot(true);
    QObject::connect(&timeout,&QTimer::timeout,&loop,[&]{error="Tempo limite de rede esgotado";reply->abort();loop.quit();});
    QObject::connect(reply,&QNetworkReply::finished,&loop,&QEventLoop::quit);
    timeout.start(165000);loop.exec();timeout.stop();
    const auto bytes=reply->readAll();const int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if(error.isEmpty()&&(reply->error()!=QNetworkReply::NoError||http>=400)){
        const auto err=QJsonDocument::fromJson(bytes).object().value("error").toObject();
        if(http==403)error="Google 403: acesso negado. Verifique chave, projeto, permissao da API e modelo autorizado.";
        else error=QString("Google HTTP %1: %2").arg(http).arg(err.value("message").toString(reply->errorString()).left(450));
    }
    reply->deleteLater();
    if(!error.isEmpty())return {};
    QJsonParseError p;const auto doc=QJsonDocument::fromJson(bytes,&p);
    if(!doc.isObject()||p.error!=QJsonParseError::NoError)error="Google retornou JSON invalido";
    return doc.object();
}
QString expand(QString text,const QJsonObject& c,QString& error,
               const QJsonObject& config={},const QJsonObject& program={}){
    text=CatarinaWeatherPrompt::expand(catarinaStationExpand(text,config,program),c);
    static const QRegularExpression musicalList(R"(\{(ULTIMAS_MUSICAS|PROXIMAS_MUSICAS)(?:\((\d{1,2})\))?\})",QRegularExpression::CaseInsensitiveOption);
    for(;;){
        const auto match=musicalList.match(text);
        if(!match.hasMatch())break;
        const QString name=match.captured(1).toUpper();
        const int count=qBound(1,match.captured(2).isEmpty()?5:match.captured(2).toInt(),25);
        const auto list=c.value(name+"_LISTA").toArray();
        const int size=int(list.size());
        const int first=name=="ULTIMAS_MUSICAS"?qMax(0,size-count):0;
        const int last=name=="ULTIMAS_MUSICAS"?size:qMin(size,count);
        QStringList items;
        for(int i=first;i<last;++i)items<<list.at(i).toString();
        text.replace(match.capturedStart(),match.capturedLength(),items.isEmpty()?QString("informacao musical indisponivel"):items.join(" | "));
    }
    const QStringList names={"HORA_CERTA","HORA_PROGRAMADA","DATA_ATUAL","PROXIMA_MUSICA","MUSICA_ANTERIOR","PROGRAMA",
        "MUSICAS_ANTERIORES_BLOCO","MUSICAS_PROXIMO_BLOCO","TOP10_RANKING","TOP10_10_A_6","TOP10_5_A_1","TOP10_CAMPEA"};
    for(const auto& n:names){
        const QString token="{"+n+"}";
        if(!text.contains(token,Qt::CaseInsensitive))continue;
        QString repl=c.value(n).toString().trimmed();
        if(repl.isEmpty()){
            if(n=="HORA_CERTA" || n=="HORA_PROGRAMADA")
                repl=QTime::currentTime().toString("HH:mm");
            else if(n=="DATA_ATUAL")
                repl=QLocale(QLocale::Portuguese,QLocale::Brazil)
                    .toString(QDate::currentDate(),"dddd, d 'de' MMMM 'de' yyyy");
            else if(n=="PROGRAMA")repl="Catarina FM";
            else if(n=="PROXIMA_MUSICA")repl="a proxima musica";
            else if(n=="MUSICA_ANTERIOR")repl="a musica anterior";
            else repl="informacao musical indisponivel";
        }
        // Um dado opcional ausente nao aborta toda a geracao.
        text.replace(token,repl,Qt::CaseInsensitive);
    }
    // Recusar placeholders nao resolvidos, impedindo o Google de inventar informacoes.
    static const QRegularExpression unresolved(R"(\{[A-Z_]{3,}\})");
    if(unresolved.match(text).hasMatch())error="Comando inclui variavel nao resolvida";
    return text;
}
QByteArray wrapPcm(const QByteArray& pcm){
    QByteArray wav(44,'\0');
    memcpy(wav.data(),"RIFF",4);memcpy(wav.data()+8,"WAVEfmt ",8);
    qToLittleEndian<quint32>(quint32(36+pcm.size()),reinterpret_cast<uchar*>(wav.data()+4));
    qToLittleEndian<quint32>(16,reinterpret_cast<uchar*>(wav.data()+16));
    qToLittleEndian<quint16>(1,reinterpret_cast<uchar*>(wav.data()+20));
    qToLittleEndian<quint16>(1,reinterpret_cast<uchar*>(wav.data()+22));
    qToLittleEndian<quint32>(24000,reinterpret_cast<uchar*>(wav.data()+24));
    qToLittleEndian<quint32>(48000,reinterpret_cast<uchar*>(wav.data()+28));
    qToLittleEndian<quint16>(2,reinterpret_cast<uchar*>(wav.data()+32));
    qToLittleEndian<quint16>(16,reinterpret_cast<uchar*>(wav.data()+34));
    memcpy(wav.data()+36,"data",4);
    qToLittleEndian<quint32>(quint32(pcm.size()),reinterpret_cast<uchar*>(wav.data()+40));
    wav.append(pcm);return wav;
}
bool writeAtomic(const QString& path,const QByteArray& contents,QString& error){
    if(!QDir().mkpath(QFileInfo(path).absolutePath())){
        error="Falhou ao criar pasta do audio: "+QFileInfo(path).absolutePath();
        return false;
    }
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)){
        error="Nao foi possivel abrir o destino: "+path+" | "+file.errorString();
        return false;
    }
    if(file.write(contents)!=contents.size()){
        const QString reason=file.errorString();
        file.cancelWriting();
        error="Falha ao escrever audio/manifesto: "+path+" | "+reason;
        return false;
    }
    if(!file.commit()){
        error="Falha ao substituir audio/manifesto: "+path+" | "+file.errorString()+
            " | Verifique se um player ou antivirus esta usando o arquivo.";
        return false;
    }
    return true;
}
} // namespace

int runCatarinaTtsJob(const QString& jobPath,bool validateOnly){
    QTextStream err(stderr);
    QString error;
    const auto job=readObject(jobPath,error);
    if(!error.isEmpty()){err<<error<<Qt::endl;return 2;}
    const QString commandId=job.value("commandId").toString();
    const QString output=job.value("outputPath").toString();
    const QString signature=job.value("signature").toString();
    if(commandId.isEmpty()||signature.size()!=64||QRegularExpression("^[a-f0-9]{64}$").match(signature).hasMatch()==false||
        output.isEmpty()||!output.endsWith(".wav",Qt::CaseInsensitive)||QFileInfo(output).isSymLink()){
        err<<"Pedido TTS invalido: codigo, assinatura ou destino"<<Qt::endl;return 3;
    }
    // GUI and detached AR worker may request the same occurrence. Exactly
    // one producer may write its WAV/manifest pair.
    QLockFile generationLock(QDir::cleanPath(QFileInfo(output).absoluteFilePath())+".generate.lock");
    generationLock.setStaleLockTime(0);
    if(!validateOnly&&!generationLock.tryLock(0)){
        err<<"Geracao desta ocorrencia ja em andamento"<<Qt::endl;return 20;
    }
    const QString catalogFile=job.value("catalogPath").toString().trimmed();
    if(catalogFile.isEmpty()){
        err<<"Pedido TTS nao informa o cadastro usado pela botoneira"<<Qt::endl;return 4;
    }
    const auto data=readObject(catalogFile,error);
    if(!error.isEmpty()){err<<error<<Qt::endl;return 4;}
    QFile catalogReader(catalogFile);
    if(!catalogReader.open(QIODevice::ReadOnly)){
        err<<"Cadastro TTS nao pode ser aberto: "<<catalogReader.errorString()<<Qt::endl;return 4;
    }
    const QString digest=QString::fromLatin1(QCryptographicHash::hash(
        catalogReader.readAll(),QCryptographicHash::Sha256).toHex());
    Q_UNUSED(digest); // SHA total e apenas diagnostico, nao invalida outros atalhos.
    const auto cmd=findId(data.value("comandos").toArray(),commandId);
    const auto program=findId(data.value("programas").toArray(),cmd.value("programaId").toString());
    auto voice=findId(data.value("locutores").toArray(),cmd.value("locutorId").toString());
    const auto configForSignature=data.value("config").toObject();
    const QJsonObject models{{"modeloGemini",configForSignature.value("modeloGemini").toString("gemini-3.8-flash")},
        {"modeloGeminiTTS",configForSignature.value("modeloGeminiTTS").toString("gemini-3.8-flash-tts")}};
    const QJsonObject source{{"command",cmd},{"program",program},{"voice",voice},
        {"context",job.value("context").toObject()},{"models",models}};
    const QString currentSignature=QString::fromLatin1(QCryptographicHash::hash(
        QJsonDocument(source).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex());
    if(currentSignature!=signature){
        err<<"Comando TTS, texto, voz ou modelos alterados. Gere novamente."<<Qt::endl;
        return 17;
    }
    const bool hour=cmd.value("tipoSistema").toString()=="hora_certa";
    if(job.value("isHour").toBool()!=hour){
        err<<"Tipo de comando alterado; pedido cancelado"<<Qt::endl;return 5;
    }
    const auto refrainCommand=catarina::ttsrefrain::registeredCommand(cmd,program);
    const auto binding=job.value("context").toObject().value("REFRAO_BINDING").toObject();
    if(refrainCommand.present&&(!refrainCommand.valid||hour||binding.isEmpty())){
        err<<"@REFRAO: comando invalido ou trecho nao preparado"<<Qt::endl;return 19;
    }
    if(!refrainCommand.present&&!binding.isEmpty()){err<<"@REFRAO: pedido incoerente"<<Qt::endl;return 19;}
    QString manualText=cmd.value("textoManual").toString().trimmed();
    const bool hasPrompt=!cmd.value("prompt").toString().trimmed().isEmpty() ||
        !program.value("prompt").toString().trimmed().isEmpty();
    if(!hour && manualText.isEmpty() && !hasPrompt){
        err<<"Comando sem texto e sem prompt para gerar"<<Qt::endl;
        return 5;
    }
    if(voice.isEmpty()){
        // Nao adivinhar locutor quando o comando nao tiver voz selecionada.
        err<<"Comando sem locutor: abra PROMPTS no Catarina TTS e selecione um locutor"<<Qt::endl;return 5;
    }
    if(cmd.isEmpty() || (!hour && manualText.isEmpty() && !hasPrompt)){
        err<<"Comando nao encontrado ou sem texto/prompt"<<Qt::endl;return 6;
    }
    if(!hour && cmd.value("codigoGrade").toString().trimmed().isEmpty()){
        err<<"Comando sem Codigo GRADE; salve-o na botoneira TTS"<<Qt::endl;return 6;
    }
    const QString date=job.value("dataReferencia").toString();
    // A stale daily manual text must not mask a valid generation prompt.
    if(!hour && job.value("validadeAudio").toString("diario")!="permanente" &&
       cmd.value("dataTexto").toString()!=date && !manualText.isEmpty()){
        if(hasPrompt)manualText.clear();
        else{err<<"Texto manual de outra data; atualize ou forneca um prompt."<<Qt::endl;return 18;}
    }
    if(!catarina::ttspolicy::canGenerateContent(
       job.value("validadeAudio").toString("diario").toStdString(),
       cmd.value("dataTexto").toString().toStdString(),date.toStdString(),
       QDate::currentDate().toString("yyyy-MM-dd").toStdString(),
       !manualText.isEmpty(),hasPrompt,hour)){
        err<<(manualText.isEmpty()?
            "Comando sem texto manual ou prompt valido para gerar a locucao de hoje.":
            "Texto manual nao atualizado para hoje. Nenhum audio antigo sera publicado.")<<Qt::endl;
        return 18;
    }
    if(validateOnly){QTextStream(stdout)<<"VALIDO: "<<cmd.value("nome").toString()<<Qt::endl;return 0;}
    // Cache exige assinatura atual e WAV real. Falha nao declara arquivo pronto.
    const QString manifest=output+".json";
    QString oldError;
    const auto previous=readObject(manifest,oldError);
    if(oldError.isEmpty() && previous.value("signature").toString()==signature){
        const QFileInfo audio(output);
        if(audio.isFile() && !audio.isSymLink() && audio.size()>44){
            QFile f(output);
            if(f.open(QIODevice::ReadOnly)){
                const QByteArray bytes=f.readAll();
                const QString digest=QString::fromLatin1(QCryptographicHash::hash(
                    bytes,QCryptographicHash::Sha256).toHex());
                if(bytes.size()>=128 && bytes.startsWith("RIFF") && bytes.mid(8,4)=="WAVE" &&
                   digest==previous.value("audioSha256").toString())return 0;
            }
        }
    }
    const QByteArray key=googleCredential().trimmed();
    if(key.isEmpty()){err<<"Chave Google nao encontrada no Gerenciador de Credenciais do TTS"<<Qt::endl;return 7;}
    const auto context=job.value("context").toObject();
    QString text=refrainCommand.present?catarina::ttsrefrain::withoutCommand(manualText).trimmed():manualText;
    if(refrainCommand.present&&!manualText.isEmpty()&&text.isEmpty()){
        err<<"@REFRAO: inclua uma locucao antes do comando"<<Qt::endl;return 19;
    }
    if(hour){
        const QString minute=job.value("clockMinute").toString();
        // Pode preparar o PROXIMO minuto antes de chegar, mas nunca uma hora
        // ja vencida ou uma previsao distante.
        const QDateTime target=QDateTime::fromString(minute,"yyyy-MM-dd HH:mm");
        const QDateTime nowClock=QDateTime::currentDateTime();
        if(!target.isValid() || nowClock>=target.addSecs(300) ||
           target>nowClock.addSecs(420)){
            err<<"Hora Certa: horario previsto venceu ou esta distante"<<Qt::endl;return 18;
        }
        const QTime at=QTime::fromString(context.value("HORA_CERTA").toString(),"HH:mm");
        if(!at.isValid()||minute.right(5)!=at.toString("HH:mm")){
            err<<"Hora Certa: horario do pedido incoerente"<<Qt::endl;return 18;
        }
        const int variant=(at.hour()*60+at.minute())%7;
        text=QString::fromUtf8(HoraCerta::frase(at.hour(),at.minute(),variant).c_str());
    }
    const auto settings=data.value("config").toObject();
    QJsonObject expansionContext=context;
    if(!program.value("nome").toString().trimmed().isEmpty())
        expansionContext["PROGRAMA"]=program.value("nome").toString();
    if(text.isEmpty()){
        // Comandos sem texto manual usam prompt; diarios exigem conteudo atual.
        // Somente comandos permanentes sem texto manual podem usar geracao
        // automatica do texto. O motor nao inventa noticias diarias.
        QString prompt="Crie uma locucao natural para radio em portugues brasileiro. Responda SOMENTE o texto falado.\n";
        prompt+="Data de referencia da TRANSMISSAO (nao a data da geracao): "+date+" | "+
            context.value("DATA_ATUAL").toString()+"\n";
        prompt+="Quando mencionar hoje, dia da semana ou data, use exclusivamente a data de referencia. "
                "Nao copie datas de exemplos; nao use a data atual do servidor. "
                "Se a informacao depender de dados futuros ainda indisponiveis, nao invente.\n";
        prompt+="Programa: "+program.value("nome").toString()+"\n";
        prompt+="Orientacoes do programa: "+expand(refrainCommand.present?catarina::ttsrefrain::withoutCommand(program.value("prompt").toString()):program.value("prompt").toString(),expansionContext,error,settings,program)+"\n";
        prompt+="Comando: "+cmd.value("nome").toString()+"\n";
        prompt+="Instrucoes: "+expand(refrainCommand.present?catarina::ttsrefrain::withoutCommand(cmd.value("prompt").toString()):cmd.value("prompt").toString(),expansionContext,error,settings,program)+"\n";
        if(!error.isEmpty()){err<<error<<Qt::endl;return 8;}
        prompt+="Exemplo de estilo (nao copiar dados antigos): "+expand(refrainCommand.present?catarina::ttsrefrain::withoutCommand(cmd.value("exemplo").toString()):cmd.value("exemplo").toString(),expansionContext,error,settings,program)+"\n";
        prompt+="\nContexto musical confirmado da GRADE programada (nao e historico comprovado): ";
        const QString commandName=cmd.value("nome").toString().toUpper();
        QString rankKey;
        if(commandName.contains("FECHA")&&commandName.contains("1"))rankKey="TOP10_10_A_6";
        else if(commandName.contains("ENCERR"))rankKey="TOP10_5_A_1";
        if(!rankKey.isEmpty()&&!context.value(rankKey).toString().isEmpty())
            prompt+=context.value(rankKey).toString()+"\n";
        prompt+="Musica anterior: "+context.value("MUSICA_ANTERIOR").toString()+"\n";
        prompt+="Proxima musica: "+context.value("PROXIMA_MUSICA").toString()+"\n";
        prompt+="Use apenas dados confirmados. Para locucao musical, omita dados opcionais ausentes e faca uma transicao natural; "
                "nao recuse a fala inteira por falta de nomes. As datas e horas do exemplo NAO sao dados desta edicao. "
                "Hora de uma locucao preproduzida e apenas prevista: se houver incerteza, omita. "
                "Quando temperatura, sensacao termica, hora ou condicao do tempo forem apenas complementares e estiverem ausentes, omita-as e anuncie normalmente o quadro ou o meteorologista; nunca reutilize dados do exemplo. "
                "Nao invente noticias, temperaturas, artistas, musicas ou horarios. "
                "Se a pauta factual essencial (noticia, saude, alerta) nao tiver dados suficientes, responda: DADOS ATUALIZADOS NECESSARIOS.";
        if(!error.isEmpty()){err<<error<<Qt::endl;return 8;}
        const QString model=settings.value("modeloGemini").toString("gemini-3.8-flash");
        const auto result=requestJson(QUrl("https://generativelanguage.googleapis.com/v1beta/interactions"),
            QJsonObject{{"model",model},{"input",prompt}},key,error);
        if(!error.isEmpty()){err<<error<<Qt::endl;return 9;}
        text=result.value("output_text").toString();
        if(text.isEmpty())text=findText(result.value("outputs"));
        if(text.isEmpty())text=findText(result.value("steps"));
        text=text.trimmed();
        if(text.isEmpty()||text.contains("DADOS ATUALIZADOS NECESSARIOS",Qt::CaseInsensitive)){
            err<<"Texto nao foi produzido com dados confiaveis"<<Qt::endl;return 10;
        }
    }
    if(refrainCommand.present){
        text=catarina::ttsrefrain::withoutCommand(text).trimmed();
        if(!manualText.isEmpty())text=expand(text,expansionContext,error,settings,program);
        if(!error.isEmpty()||text.isEmpty()||text.contains("@REFRAO",Qt::CaseInsensitive)){
            err<<"@REFRAO: locucao invalida ou instrucao residual"<<Qt::endl;return 19;
        }
    }
    QString style=cmd.value("estiloTTS").toString();
    if(style.isEmpty())style=program.value("estiloTTS").toString();
    const QString instructions=program.value("instrucaoVoz").toString()+"\n"+cmd.value("instrucaoVoz").toString();
    const auto speech=Interpretacao::compor(voice,style,65,false,instructions);
    const auto part=Interpretacao::parteComEstilo(text,speech);
    QJsonObject ttsBody;
    ttsBody["model"]=settings.value("modeloGeminiTTS").toString("gemini-3.8-flash-tts");
    ttsBody["input"]=QJsonArray{QJsonObject{{"type","user_input"},{"content",QJsonArray{part}}}};
    ttsBody["response_format"]=QJsonObject{{"type","audio"},{"mime_type","audio/wav"}};
    ttsBody["generation_config"]=QJsonObject{{"speech_config",
        QJsonArray{QJsonObject{{"voice",voice.value("vozGoogle").toString()}}}}};
    const auto voiced=requestJson(QUrl("https://generativelanguage.googleapis.com/v1beta/interactions"),ttsBody,key,error);
    if(!error.isEmpty()){err<<error<<Qt::endl;return 11;}
    QString encoded=voiced.value("output_audio").toObject().value("data").toString();
    QString mime=voiced.value("output_audio").toObject().value("mime_type").toString();
    if(encoded.isEmpty()){
        for(const auto& entry:voiced.value("steps").toArray())for(const auto& segment:entry.toObject().value("content").toArray()){
            const auto o=segment.toObject();if(o.value("type").toString()=="audio"){
                encoded=o.value("data").toString();mime=o.value("mime_type").toString();
            }
        }
    }
    if(encoded.isEmpty())for(const auto& entry:voiced.value("outputs").toArray()){
        const auto o=entry.toObject();if(o.value("type").toString()=="audio")encoded=o.value("data").toString();
    }
    if(encoded.isEmpty()){err<<"Google nao retornou audio"<<Qt::endl;return 12;}
    QByteArray wav=QByteArray::fromBase64(encoded.toUtf8());
    if(!wav.startsWith("RIFF")){
        if(mime.contains("pcm",Qt::CaseInsensitive)||mime.contains("l16",Qt::CaseInsensitive))wav=wrapPcm(wav);
        else {err<<"Formato de audio nao suportado"<<Qt::endl;return 13;}
    }
    if(wav.size()<128||wav.mid(8,4)!="WAVE"){
        err<<"Audio invalido, nenhum WAV publicado"<<Qt::endl;return 14;
    }
    // REV6.8: ganho + compressor opcional, sem limitador somente no WAV TTS gerado.
    // Processa em memoria antes da publicacao atomica, sem reler a API.
    // A mixagem e o audio ja no AR nao sao alterados. Para ouvir novo ganho,
    // gerar/atualizar a locucao; arquivos anteriores sao preservados.
    const QSettings fxPrefs;
    catarina::ttsfx::Settings fx;
    fx.gainDb=std::clamp(fxPrefs.value("tts_fx/gain_db_v2",12.0).toDouble(),0.0,24.0);
    fx.voiceLevel=std::clamp(voice.value("volume").toInt(100)/100.0,0.5,1.5);
    fx.compressor=fxPrefs.value("tts_fx/compressor",true).toBool();
    const auto originalWav=wav;
    std::vector<std::uint8_t> bytes(wav.begin(),wav.end());
    const auto fxResult=catarina::ttsfx::process(bytes,fx);
    if(fxResult.processed)
        wav=QByteArray(reinterpret_cast<const char*>(bytes.data()),qsizetype(bytes.size()));
    else wav=originalWav; // formato nao suportado: tocar original com segurança
    if(hour){
        const QDateTime target=QDateTime::fromString(
            job.value("clockMinute").toString(),"yyyy-MM-dd HH:mm");
        if(!target.isValid() || QDateTime::currentDateTime()>=target.addSecs(300)){
            err<<"Hora Certa: minuto expirou durante a sintese. WAV antigo nao publicado."<<Qt::endl;
            return 18;
        }
    }
    if(refrainCommand.present){
        const QString original=binding.value("path").toString(),clip=binding.value("clip").toString();
        const auto range=catarina::ttsrefrain::selectedRange(original,refrainCommand);
        if(!range||catarina::refrain::stamp(original)!=binding.value("stamp").toString()||
           range->startMs!=qint64(binding.value("start").toDouble())||range->endMs!=qint64(binding.value("end").toDouble())||
           catarina::refrain::cachedClipMs(clip)<=0){err<<"@REFRAO: trecho alterado durante a geracao"<<Qt::endl;return 19;}
        QFile file(clip);
        if(!file.open(QIODevice::ReadOnly)||file.size()>50*1024*1024){err<<"@REFRAO: WAV indisponivel"<<Qt::endl;return 19;}
        const auto clipBytes=file.readAll();
        auto result=catarina::ttsrefrain::append(std::vector<std::uint8_t>(wav.begin(),wav.end()),
            std::vector<std::uint8_t>(clipBytes.begin(),clipBytes.end()));
        if(!result){err<<"@REFRAO: formato PCM incompativel"<<Qt::endl;return 19;}
        wav=QByteArray(reinterpret_cast<const char*>(result->data()),qsizetype(result->size()));
    }
    // The caller may have published a different request while synthesis was
    // in flight. Never commit the old audio against the new request.
    QString latestError;
    if(readObject(jobPath,latestError)!=job||!latestError.isEmpty()){
        err<<"Pedido TTS mudou durante a sintese; audio antigo nao publicado"<<Qt::endl;return 17;
    }
    if(!writeAtomic(output,wav,error)){err<<error<<Qt::endl;return 15;}
    QJsonObject meta{{"commandId",commandId},{"signature",signature},
        {"occurrenceId",job.value("occurrenceId")},{"dataReferencia",date},
        {"generatedAt",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
        {"text",text},{"audioSha256",QString::fromLatin1(QCryptographicHash::hash(wav,QCryptographicHash::Sha256).toHex())},
        {"processamentoVoz",fxResult.processed?(fx.compressor?"GANHO + COMPRESSOR (SEM LIMITADOR)":"GANHO DIRETO (SEM LIMITADOR)"):"WAV ORIGINAL"},
        {"rmsAntesDb",fxResult.rmsBefore>0?20.0*std::log10(fxResult.rmsBefore):-120.0},
        {"rmsDepoisDb",fxResult.rmsAfter>0?20.0*std::log10(fxResult.rmsAfter):-120.0},
        {"amostrasSaturadas",double(fxResult.clippedSamples)},
        {"amostrasTotal",double(fxResult.totalSamples)},
        {"ganhoDb",fx.gainDb},{"nivelLocutor",fx.voiceLevel}};
    if(!writeAtomic(manifest,QJsonDocument(meta).toJson(QJsonDocument::Indented),error)){
        err<<error<<Qt::endl;return 16;
    }
    QTextStream(stdout)<<"WAV PRONTO "<<output<<Qt::endl;
    return 0;
}
