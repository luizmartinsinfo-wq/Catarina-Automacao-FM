#include "../weather_prompt.hpp"
#include <QtWidgets>
#include <QtNetwork>
#include <QtEndian>
#include <QtMultimedia/QMediaPlayer>
#include <QtMultimedia/QAudioOutput>
#include "tts_integrated.hpp"
#include "audiomixer.h"
#include "waveform.h"
#include "horacerta.h"
#include "horacerta_panel.h"
#include "interpretacao.h"
#include "batch_tts.h"
#include "station_tokens.hpp"
#include "../tts_bed_settings.hpp"
#include "../leituradialog.hpp"
#include <QProgressBar>
#include <QElapsedTimer>
#include <QProcess>
#include <QPointer>
#include <cmath>
#include <cstring>
#include <string>
#include <memory>
#ifdef Q_OS_WIN
#include <windows.h>
#include <wincred.h>
#endif

// CATARINA TTS V6.5 integrado no Catarina Automacao FM R21Z18F.
// Chaves em Windows Credential Manager; dados nao sensiveis em JSON atomico.
namespace {
const QString kGoogleCred = QStringLiteral("CATARINA_TTS_GOOGLE_API");
const QString kOpenAICred = QStringLiteral("CATARINA_TTS_OPENAI_API");
QString dataPath() { return integratedTtsDataPath(); }

QString safeFilename(QString value) {
    value = value.trimmed();
    value.replace(QRegularExpression("[<>:\"/\\\\|?*]"), "_");
    return value.isEmpty() ? "locucao_tts" : value.left(80);
}
QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
QString findTextRecursively(const QJsonValue& value) {
    if (value.isObject()) {
        const QJsonObject object = value.toObject();
        if (object.value("text").isString()) return object.value("text").toString();
        for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
            if (it.key() == "thought" || it.key() == "reasoning") continue;
            const QString nested = findTextRecursively(it.value());
            if (!nested.isEmpty()) return nested;
        }
    } else if (value.isArray()) {
        for (const QJsonValue& child : value.toArray()) {
            const QString nested = findTextRecursively(child);
            if (!nested.isEmpty()) return nested;
        }
    }
    return {};
}
QByteArray credential(const QString& name) {
#ifdef Q_OS_WIN
    PCREDENTIALW entry = nullptr;
    const std::wstring target = name.toStdWString();
    if (CredReadW(target.c_str(), CRED_TYPE_GENERIC, 0, &entry) && entry) {
        const QByteArray secret(reinterpret_cast<const char*>(entry->CredentialBlob), int(entry->CredentialBlobSize));
        CredFree(entry);
        // Chaves copiadas podem conter CR/LF e espacos nas extremidades.
        // Nao alterar caracteres internos e nunca registrar o valor.
        return secret.trimmed();
    }
#else
    Q_UNUSED(name)
#endif
    return {};
}
bool saveCredential(const QString& name, const QByteArray& secret) {
#ifdef Q_OS_WIN
    const QByteArray clean = secret.trimmed();
    if (clean.isEmpty() || clean.contains('\n') || clean.contains('\r') || clean.contains('\0')) return false;
    const std::wstring target = name.toStdWString();
    CREDENTIALW cred{};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = const_cast<wchar_t*>(target.c_str());
    cred.CredentialBlobSize = DWORD(clean.size());
    cred.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char*>(clean.constData()));
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    cred.UserName = const_cast<wchar_t*>(L"CatarinaTTS");
    if (!CredWriteW(&cred, 0)) return false;
    // A confirmacao exige leitura do mesmo segredo pelo usuario Windows atual.
    return credential(name) == clean;
#else
    Q_UNUSED(name) Q_UNUSED(secret)
    return false;
#endif
}
bool deleteCredential(const QString& name) {
#ifdef Q_OS_WIN
    const std::wstring target = name.toStdWString();
    return CredDeleteW(target.c_str(), CRED_TYPE_GENERIC, 0) != FALSE;
#else
    Q_UNUSED(name)
    return false;
#endif
}

// Montagem unica para producao e testes: mesmo cabecalho, endpoint e politica.
// Desabilita redirecionamentos automaticos para evitar perder ou expor credenciais.
QNetworkRequest authenticatedJsonRequest(const QUrl& url, const QByteArray& storedKey,
                                        bool google, int timeoutMs = 120000) {
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader(google ? "x-goog-api-key" : "Authorization",
                     google ? storedKey.trimmed() : QByteArray("Bearer ") + storedKey.trimmed());
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setTransferTimeout(timeoutMs);
    return req;
}
QString redactedErrorMessage(QString value) {
    value.replace(QRegularExpression(QStringLiteral("\\bsk-[A-Za-z0-9_-]{8,}\\b")), "[chave oculta]");
    value.replace(QRegularExpression(QStringLiteral("\\bAIza[A-Za-z0-9_-]{12,}\\b")), "[chave oculta]");
    value.replace(QRegularExpression(QStringLiteral("\\bAQ\\.[A-Za-z0-9_-]{10,}\\b")), "[chave oculta]");
    value.replace(QRegularExpression(QStringLiteral("Bearer\\s+[^\\s]+"), QRegularExpression::CaseInsensitiveOption), "Bearer [oculto]");
    return value.left(350);
}
// Mono PCM16 WAV. O nivelamento desta versao e por pico; nao e normalizacao LUFS.
quint16 read16(const QByteArray& b, int pos) {
    return qFromLittleEndian<quint16>(reinterpret_cast<const uchar*>(b.constData() + pos));
}
quint32 read32(const QByteArray& b, int pos) {
    return qFromLittleEndian<quint32>(reinterpret_cast<const uchar*>(b.constData() + pos));
}
void write16(QByteArray& b, int pos, quint16 v) {
    qToLittleEndian<quint16>(v, reinterpret_cast<uchar*>(b.data() + pos));
}
QByteArray wrapPcm(const QByteArray& pcm, quint32 sampleRate = 24000) {
    QByteArray wav(44, '\0');
    memcpy(wav.data(), "RIFF", 4); write16(wav, 20, 1); write16(wav, 22, 1);
    memcpy(wav.data()+8, "WAVEfmt ", 8);
    qToLittleEndian<quint32>(36 + quint32(pcm.size()), reinterpret_cast<uchar*>(wav.data()+4));
    qToLittleEndian<quint32>(16, reinterpret_cast<uchar*>(wav.data()+16));
    qToLittleEndian<quint32>(sampleRate, reinterpret_cast<uchar*>(wav.data()+24));
    qToLittleEndian<quint32>(sampleRate*2, reinterpret_cast<uchar*>(wav.data()+28));
    write16(wav, 32, 2); write16(wav, 34, 16);
    memcpy(wav.data()+36, "data", 4);
    qToLittleEndian<quint32>(quint32(pcm.size()), reinterpret_cast<uchar*>(wav.data()+40));
    wav.append(pcm);
    return wav;
}
// Retorna falso se nao e PCM16 valido; preserva o arquivo original sem alterar.
bool normalizeWavPeak(QByteArray& wav, int peakDb = -1) {
    if (wav.size() < 44 || wav.left(4) != "RIFF" || wav.mid(8,4) != "WAVE") return false;
    int offset = 12, dataPos = -1, dataBytes = 0; bool pcm16 = false;
    while (offset + 8 <= wav.size()) {
        const quint32 len = read32(wav, offset+4);
        if (len > quint32(wav.size()-offset-8)) return false;
        if (wav.mid(offset,4) == "fmt " && len >= 16)
            pcm16 = (read16(wav, offset+8)==1 && read16(wav,offset+22)==16);
        if (wav.mid(offset,4) == "data") { dataPos = offset+8; dataBytes = int(len); }
        offset += 8 + int(len) + int(len%2);
    }
    if (!pcm16 || dataPos<0 || dataBytes<2 || dataBytes%2) return false;
    int peak=0;
    for (int i=dataPos; i<dataPos+dataBytes; i+=2) {
        const int sample = qint16(read16(wav,i));
        peak = qMax(peak, std::abs(sample));
    }
    if (peak==0) return true;
    const double target=32767.0*std::pow(10.0, double(peakDb)/20.0);
    // Evitar ganho extremo de arquivos quase silenciosos.
    const double gain=qMin(4.0, target/double(peak));
    for (int i=dataPos; i<dataPos+dataBytes; i+=2) {
        const int sample=qint16(read16(wav,i));
        const int scaled=qBound(-32768, int(std::lround(double(sample)*gain)), 32767);
        write16(wav,i,quint16(qint16(scaled)));
    }
    return true;
}
qint64 wavLengthMs(const QString& path) {
    QFile f(path);if(!f.open(QIODevice::ReadOnly))return 0;
    const QByteArray h=f.read(44);
    if(h.size()<44 || h.left(4)!="RIFF" || h.mid(8,4)!="WAVE")return 0;
    const quint32 rate=read32(h,28),bytes=read32(h,40);
    return rate? qint64(bytes)*1000/qint64(rate):0;
}
QString ffmpegLocation() {
    const QString local=QDir(QCoreApplication::applicationDirPath()).filePath("ffmpeg.exe");
    if(QFileInfo::exists(local))return local;
    QString exe=QStandardPaths::findExecutable("ffmpeg.exe");if(!exe.isEmpty())return exe;
    exe=QStandardPaths::findExecutable("ffmpeg");if(!exe.isEmpty())return exe;
    const QStringList candidates={"C:/ffmpeg/bin/ffmpeg.exe","C:/Program Files/ffmpeg/bin/ffmpeg.exe"};
    for(const QString& c:candidates)if(QFileInfo::exists(c))return c;
    return {};
}
QString chosenStem(QString p) {
    if(p.endsWith(".wav",Qt::CaseInsensitive) || p.endsWith(".mp3",Qt::CaseInsensitive))p.chop(4);
    return p;
}
QString responseError(const QByteArray& bytes, int http, bool google=true) {
    const QJsonObject error=QJsonDocument::fromJson(bytes).object().value("error").toObject();
    QString description=error.value("message").toString();
    const QString status=error.value("status").toString();
    QString reason;
    for(const QJsonValue& detail : error.value("details").toArray()) {
        const QString candidate=detail.toObject().value("reason").toString();
        if(!candidate.isEmpty()){reason=candidate;break;}
    }
    if(description.isEmpty())description=QString::fromUtf8(bytes.left(350));
    QString result=QString("HTTP %1").arg(http);
    if(!status.isEmpty())result+=" ("+status+")";
    if(!reason.isEmpty())result+=" ["+reason+"]";
    if(http==401 && !google)result+=" - OpenAI informa falha na autenticacao. Se disser 'Missing bearer', o servidor nao reconheceu o cabecalho.";
    else if(http==401)result+=" - Google nao reconheceu a autenticacao.";
    else if(http==403 && google)result+=" - Google recusou acesso; pode ser permissao do projeto, restricao da chave ou modelo.";
    else if(http==403)result+=" - OpenAI recusou o acesso solicitado.";
    else if(http==0)result+=" - Falha de rede; confira SSL, proxy ou conexao.";
    if(!description.isEmpty())result+=" | "+redactedErrorMessage(description);
    return result.left(620);
}
}

class CatarinaWindow : public QMainWindow {
public:
    CatarinaWindow() {
        setWindowTitle("CATARINA AUTOMACAO FM | Estúdio TTS | REV6.12");
        setMinimumSize(1000,650); resize(1300,820);
        readData();
        mixer=new AudioMixer(this);
        mediaPlayer=new QMediaPlayer(this);
        mediaOutput=new QAudioOutput(this);
        mediaOutput->setVolume(1.0);
        mediaPlayer->setAudioOutput(mediaOutput);
        connect(mediaPlayer,&QMediaPlayer::positionChanged,this,[this](qint64 pos){
            const QString path=mediaPlayer->source().toLocalFile();
            for(WaveformView* wave:{voiceWave,musicWave,finalWave})
                if(wave && QFileInfo(wave->audioFile()).absoluteFilePath()==QFileInfo(path).absoluteFilePath())
                    wave->setPlayhead(pos);
        });
        buildUi(); refreshAll(); loadHourCommand();
        statusBar()->showMessage("Dados locais salvos automaticamente ao clicar em Salvar. A central TTS esta integrada a automacao.");
        setStyleSheet(R"QSS(
          QMainWindow, QWidget { background:#151d28; color:#e8eff6; font-family:'Segoe UI'; font-size:12px; }
          QLineEdit,QTextEdit,QPlainTextEdit,QListWidget,QComboBox,QTimeEdit,QSpinBox {
            background:#243143; border:1px solid #3e5168; border-radius:6px; color:#f2f6fc; padding:7px; }
          QListWidget::item { padding:9px; border-bottom:1px solid #303e50; }
          QListWidget::item:selected { background:#146391; border-radius:5px; }
          QPushButton { background:#216a98; color:white; padding:9px 14px; border-radius:6px; font-weight:600; }
          QPushButton:hover { background:#3289be; }
          QPushButton:disabled { background:#334354; color:#8796a4; }
          QPushButton#danger { background:#6c3b46; }
          QTabWidget::pane { border:1px solid #35485b; }
          QTabBar::tab { background:#233448; color:#b5c7d6; padding:12px 15px; margin-right:2px; }
          QTabBar::tab:selected { color:white; background:#146391; }
          QGroupBox { border:1px solid #3a4e64; border-radius:8px; margin-top:12px; padding:12px; font-weight:600; }
          QGroupBox::title { subcontrol-origin:margin; left:12px; padding:0 5px; }
          QLabel#heading {font-size:19px; font-weight:700; color:#eaf4ff;}
          QLabel#hint {color:#98b3ca;}
          QScrollArea {border:none;}
        )QSS");
    }
private:
    QJsonArray voices, programs, commands, savedTexts;
    // Estado carregado: resolve alteracoes feitas pela botoneira enquanto o produtor esta aberto.
    QHash<QString,QJsonObject> baselineCommands_;
    QJsonObject config;
    QNetworkAccessManager network;
    QTabWidget* tabs=nullptr;
    AudioMixer* mixer=nullptr;
    QMediaPlayer* mediaPlayer=nullptr;
    QAudioOutput* mediaOutput=nullptr;
    QString lastPreview;
    QString lastVoiceTest;
    QPointer<QNetworkReply> activeReply;
    QPointer<QProcess> encoderProcess;
    QTimer* elapsedTicker=nullptr;
    QElapsedTimer generationElapsed;
    qint64 encoderDurationMs_=0;
    QByteArray encoderOutput_;
    std::function<void(bool,QString)> encoderFinished_;

    QListWidget *voiceList=nullptr, *programList=nullptr, *programBlocksList=nullptr, *commandList=nullptr, *libraryList=nullptr;
    QLineEdit *voiceName=nullptr, *voiceProfile=nullptr;
    QComboBox *voiceGoogle=nullptr, *voiceStyle=nullptr;
    QPlainTextEdit *voiceInstruction=nullptr;
    QSpinBox *voiceGain=nullptr;
    QString selectedVoice;
    QLineEdit *programName=nullptr;
    QTimeEdit *programStart=nullptr, *programEnd=nullptr;
    QVector<QCheckBox*> weekChecks;
    QPlainTextEdit *programPrompt=nullptr, *programExample=nullptr, *programVoiceInstr=nullptr;
    QComboBox* programStyle=nullptr, *programPresenter=nullptr;
    QString selectedProgram;
    QLineEdit *commandName=nullptr, *commandCategory=nullptr, *commandGradeCode=nullptr;
    QComboBox *commandMode=nullptr, *commandVoice=nullptr, *commandProgram=nullptr, *commandStyle=nullptr;
    QComboBox *commandValidity=nullptr;
    QPlainTextEdit *commandPrompt=nullptr, *commandExample=nullptr, *commandVoiceInstr=nullptr, *commandManualText=nullptr;
    QString selectedCommand;
    HoraCertaPanel* hourPanel=nullptr;
    QScrollArea* hourScroll=nullptr;
    int hourVariation=-1;
    QTime hourPreviewTime;
    bool hourVoiceRunning=false;

    QComboBox *prodVoice=nullptr, *prodCommand=nullptr, *prodProvider=nullptr;
    QPlainTextEdit* productionText=nullptr;
    QPlainTextEdit* productionInstructions=nullptr;
    QComboBox* prodActingStyle=nullptr;
    QSpinBox* prodActingIntensity=nullptr;
    QCheckBox* prodAllowLaugh=nullptr;
    QPlainTextEdit* prodVoiceInstruction=nullptr;
    QLineEdit* productionTitle=nullptr;
    QComboBox* savedTextPicker=nullptr;
    QComboBox* productionFormat=nullptr;
    QComboBox* productionBitrate=nullptr;
    QString selectedTextId;
    QListWidget* savedLibraryList=nullptr;
    QProgressBar* generationProgress=nullptr;
    QLabel *generationStage=nullptr,*generationClock=nullptr;
    QPushButton* cancelGenerationButton=nullptr;
    QPushButton *generateTextButton=nullptr, *generateVoiceButton=nullptr;
    QLabel *productionStatus=nullptr;
    QComboBox *geminiModel=nullptr, *ttsModel=nullptr, *openAiModel=nullptr;
    QLineEdit *googleKey=nullptr, *openAiKey=nullptr;
    QCheckBox *normalizeCheck=nullptr;
    QSpinBox *peakSpin=nullptr;
    QLineEdit *mixVoicePath=nullptr, *mixMusicPath=nullptr;
    QSlider *mixVoiceVolume=nullptr, *mixMusicVolume=nullptr;
    QLabel *mixVoiceLabel=nullptr, *mixMusicLabel=nullptr, *mixStatus=nullptr;
    QCheckBox *mixDucking=nullptr, *mixLoop=nullptr, *mixFade=nullptr, *mixNormalize=nullptr;
    QPushButton *mixPreview=nullptr, *mixExport=nullptr;
    QComboBox *mixExportFormat=nullptr,*mixBitrate=nullptr;
    QProgressBar* mixProgress=nullptr;
    WaveformView *voiceWave=nullptr,*musicWave=nullptr,*finalWave=nullptr;

public:
    void focusSettings(const QString& section){
        for(int i=0;i<tabs->count();++i){
            if(tabs->widget(i)->objectName()==section){tabs->setCurrentIndex(i);return;}
        }
    }
    void focusCommand(const QString& id){
        if(id.isEmpty())return;
        if(isHourCommand(getItem(commands,id))) {
            loadHourCommand();tabs->setCurrentWidget(hourScroll);return;
        }
        tabs->setCurrentIndex(2);
        selectListId(commandList,id);
    }
    ~CatarinaWindow() override {
        if (activeReply)activeReply->abort();
        if (encoderProcess){encoderProcess->kill();encoderProcess->waitForFinished(2000);}
        if (mediaPlayer) mediaPlayer->stop();
        if (!lastPreview.isEmpty()) QFile::remove(lastPreview);
        if (!lastVoiceTest.isEmpty()) QFile::remove(lastVoiceTest);
    }
private:
    static bool isHourCommand(const QJsonObject& o) {
        return o.value("tipoSistema").toString()=="hora_certa" ||
            o.value("nome").toString().trimmed().compare("Hora certa",Qt::CaseInsensitive)==0;
    }
    QString hourCommandId() const {
        for(const QJsonValue& v:commands) if(v.toObject().value("tipoSistema").toString()=="hora_certa")
            return v.toObject().value("id").toString();
        for(const QJsonValue& v:commands) if(isHourCommand(v.toObject()))
            return v.toObject().value("id").toString();
        return {};
    }
    void loadHourCommand() {
        if(!hourPanel)return;
        const QJsonObject o=getItem(commands,hourCommandId());
        QString prompt=o.value("prompt").toString();
        if(prompt.isEmpty() || prompt=="Informe a hora atual com naturalidade e energia. Hora: {HORA_CERTA}.")
            prompt="Crie chamadas curtas e naturais da hora certa para a Catarina FM, a radio da nossa terra. "
                   "Varie as aberturas e evite repeticoes. Pela manha, eventualmente diga bom dia; "
                   "a tarde, boa tarde; a noite, boa noite. Nao invente informacoes.";
        hourPanel->instrucoes->setPlainText(prompt);
        setComboId(hourPanel->locutor,o.value("locutorId").toString());
        Interpretacao::selecionar(hourPanel->estilo,o.value("estiloTTS").toString("hora_certa"));
        hourPanel->intensidade->setValue(o.value("intensidadeTTS").toInt(60));
        hourPanel->risadas->setChecked(o.value("permitirRisadas").toBool(false));
        hourPanel->instrucaoVoz->setPlainText(o.value("instrucaoVoz").toString());
    }
    void saveHourCommand() {
        if(!hourPanel)return;
        QString id=hourCommandId();
        if(id.isEmpty())id=newId();
        QJsonObject o=getItem(commands,id);
        o["id"]=id;
        if(o.value("nome").toString().isEmpty())o["nome"]="Hora certa";
        if(o.value("categoria").toString().isEmpty())o["categoria"]="Dinamicos";
        o["modo"]="Dinamico";
        o["tipoSistema"]="hora_certa";
        // O codigo nativo HORA_CERTA pertence somente ao banco de audios.
        // A voz Google e sempre um comando TTS separado.
        const QString oldCode=o.value("codigoGrade").toString();
        if(!oldCode.startsWith("TTS_",Qt::CaseInsensitive))
            o["codigoGrade"]="TTS_HORA_"+QString(id).remove('-').left(12).toUpper();
        o["validadeAudio"]="diario";
        o["prompt"]=hourPanel->instrucoes->toPlainText().trimmed();
        o["locutorId"]=hourPanel->locutor->currentData().toString();
        o["estiloTTS"]=hourPanel->estilo->currentData().toString();
        o["intensidadeTTS"]=hourPanel->intensidade->value();
        o["permitirRisadas"]=hourPanel->risadas->isChecked();
        o["instrucaoVoz"]=hourPanel->instrucaoVoz->toPlainText();
        const int index=findIndex(commands,id);
        if(index<0)commands.append(o);else commands.replace(index,o);
        writeData();refreshAll();
        hourPanel->situacao->setText("Comando HORA CERTA salvo. Voce pode reutiliza-lo sempre.");
    }
    void setHourPhrase(const QString& text,const QTime& at,const QString& explanation) {
        hourPreviewTime=at;
        hourPanel->previa->setPlainText(text.trimmed());
        hourPanel->ocupado(false,explanation);
        hourPanel->progresso->setValue(100);
    }
    void fallbackHour(const QTime& at,const QString& why={}) {
        const auto phrase=HoraCerta::frase(at.hour(),at.minute(),++hourVariation);
        setHourPhrase(QString::fromUtf8(phrase.c_str()),at,
            why.isEmpty()?"Frase pronta. Para ouvir, selecione o locutor e clique em Gerar voz Google e ouvir.":
                          why+" Foi gerada uma frase local sem IA.");
    }
    void makeHourTab() {
        hourPanel=new HoraCertaPanel;
        hourScroll=new QScrollArea;
        hourScroll->setWidgetResizable(true);
        hourScroll->setWidget(hourPanel);
        tabs->addTab(hourScroll,"Hora Certa");
        connect(hourPanel->salvar,&QPushButton::clicked,this,[this]{saveHourCommand();});
        connect(hourPanel->gerar,&QPushButton::clicked,this,[this]{
            saveHourCommand();generateHourPhrase();
        });
        connect(hourPanel->ouvir,&QPushButton::clicked,this,[this]{
            QString fala=hourPanel->previa->toPlainText().trimmed();
            if(fala.isEmpty()) {
                if(hourPanel->metodo->currentData().toString()!="local") {
                    QMessageBox::information(this,"Gere a frase","Primeiro clique em Gerar outra frase para criar o texto com IA.");return;
                }
                fallbackHour(hourPanel->horaEscolhida());
                fala=hourPanel->previa->toPlainText().trimmed();
            }
            const QTime agora=hourPanel->horaEscolhida();
            if(!hourPreviewTime.isValid() || agora.hour()!=hourPreviewTime.hour() || agora.minute()!=hourPreviewTime.minute()){
                hourPanel->situacao->setText("O horario mudou. Gere outra frase antes de gravar para evitar anunciar a hora errada.");
                return;
            }
            const QString voiceId=hourPanel->locutor->currentData().toString();
            if(voiceId.isEmpty()) {QMessageBox::information(this,"Locutor","Cadastre um locutor Google na aba Locutores e selecione-o aqui.");return;}
            if(credential(kGoogleCred).isEmpty()) {QMessageBox::warning(this,"Google API","Cadastre a chave Google na aba Configuracoes para gerar voz.");return;}
            hourVoiceRunning=true;
            hourPanel->ocupado(true,"Enviando a frase ao Google TTS. Aguardando a geracao...");
            createVoice(true,fala,voiceId,hourPanel->estilo->currentData().toString(),
                        hourPanel->intensidade->value(),hourPanel->risadas->isChecked(),
                        hourPanel->instrucaoVoz->toPlainText(),true);
        });
        connect(hourPanel->enviar,&QPushButton::clicked,this,[this]{
            const QString fala=hourPanel->previa->toPlainText().trimmed();
            if(fala.isEmpty()) {QMessageBox::information(this,"Texto vazio","Gere uma frase antes de enviar.");return;}
            selectedTextId.clear();
            setComboId(prodCommand,hourCommandId());
            productionTitle->setText("Hora certa "+QDate::currentDate().toString("dd-MM-yyyy")+" "+hourPreviewTime.toString("HH.mm"));
            productionText->setPlainText(fala);
            productionInstructions->clear();
            Interpretacao::selecionar(prodActingStyle,hourPanel->estilo->currentData().toString());
            prodActingIntensity->setValue(hourPanel->intensidade->value());
            prodAllowLaugh->setChecked(hourPanel->risadas->isChecked());
            prodVoiceInstruction->setPlainText(hourPanel->instrucaoVoz->toPlainText());
            setComboId(prodVoice,hourPanel->locutor->currentData().toString());
            tabs->setCurrentIndex(3);
            productionStatus->setText("Texto da Hora Certa enviado. Escolha WAV/MP3 e clique em Gerar voz.");
        });
    }

    void generateHourPhrase() {
        if(!hourPanel)return;
        const QTime at=hourPanel->horaEscolhida();
        if(hourPanel->relogioAtual->isChecked())hourPanel->horario->setTime(at);
        const QString provider=hourPanel->metodo->currentData().toString();
        if(provider=="local") {fallbackHour(at);return;}
        if(activeReply && activeReply->isRunning()) {
            hourPanel->situacao->setText("Ja existe uma geracao pela API em andamento.");return;
        }
        const bool google=(provider=="gemini");
        const QByteArray key=credential(google?kGoogleCred:kOpenAICred);
        if(key.isEmpty()) {
            fallbackHour(at,google ? "A chave Google nao foi cadastrada." : "A chave OpenAI nao foi cadastrada.");
            return;
        }
        const QString period=QString::fromUtf8(HoraCerta::periodo(at.hour()).c_str());
        const QString constraints=QStringLiteral(
            "Escreva apenas UMA frase curta de abertura para a hora certa, em portugues brasileiro, "
            "com no maximo 15 palavras, na radio Catarina FM. "
            "Periodo correto: %1. Instrucoes do operador: %2. "
            "IMPORTANTE: nao escreva numeros nem horarios; nao diga 'sao', 'eh', 'agora sao', "
            "nem invente noticias ou clima. O programa acrescentara a hora correta depois. "
            "Nao use aspas, explicacoes nem quebras de linha."
        ).arg(period,hourPanel->instrucoes->toPlainText().trimmed());
        QJsonObject body;
        if(google)body={{"model",geminiModel->currentText().trimmed()},{"input",constraints}};
        else body={{"model",openAiModel->currentText().trimmed()},{"input",constraints}};
        QNetworkRequest request=authenticatedJsonRequest(QUrl(google?
            "https://generativelanguage.googleapis.com/v1beta/interactions":
            "https://api.openai.com/v1/responses"), key, google);
        hourPanel->ocupado(true,"Gerando introducao criativa. Aguardando resposta da API...");
        QNetworkReply* reply=network.post(request,QJsonDocument(body).toJson(QJsonDocument::Compact));
        trackReply(reply,"Hora Certa");
        connect(reply,&QNetworkReply::finished,this,[this,reply,google,at]{
            const QByteArray raw=reply->readAll();
            const int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if(reply->error()!=QNetworkReply::NoError || http>=300){
                const QString err=responseError(raw,http,google);
                endGeneration(err,false);
                if(reply->error()==QNetworkReply::OperationCanceledError)
                    hourPanel->ocupado(false,"Geracao cancelada. Clique em Gerar outra frase para tentar novamente.");
                else fallbackHour(at,"A API recusou o pedido ("+err.left(160)+"). Confira a chave e o modelo em Configuracoes.");
                reply->deleteLater();return;
            }
            const QJsonObject json=QJsonDocument::fromJson(raw).object();
            QString result=json.value("output_text").toString();
            if(result.isEmpty() && google)result=findTextRecursively(json.value("outputs"));
            if(result.isEmpty() && google){
                for(const QJsonValue& step:json.value("steps").toArray()){
                    const QJsonObject obj=step.toObject();
                    if(obj.value("type").toString()!="model_output")continue;
                    for(const QJsonValue& part:obj.value("content").toArray())
                        if(part.toObject().value("type").toString()=="text")result+=part.toObject().value("text").toString();
                }
            }
            if(result.isEmpty() && !google){
                for(const QJsonValue& step:json.value("output").toArray())
                    for(const QJsonValue& part:step.toObject().value("content").toArray())
                        if(part.toObject().value("type").toString()=="output_text")result+=part.toObject().value("text").toString();
            }
            result=result.simplified();
            if(result.startsWith('"') && result.endsWith('"') && result.size()>2)result=result.mid(1,result.size()-2);
            const QString lower=result.toLower();
            const QString correctPeriod=QString::fromUtf8(HoraCerta::periodo(at.hour()).c_str());
            const bool wrongGreeting=(lower.contains("bom dia") && correctPeriod!="manhã") ||
                (lower.contains("boa tarde") && correctPeriod!="tarde") ||
                (lower.contains("boa noite") && correctPeriod=="tarde");
            if(result.isEmpty() || result.size()>180 || result.contains(QRegularExpression("[0-9:]")) ||
               lower.contains("hora certa") || lower.contains("agora são") || lower.contains("agora sao") || wrongGreeting){
                endGeneration("Resposta da IA fora das regras; usando frase local segura.",false);
                fallbackHour(at,"Resposta da IA nao passou na verificacao de horario.");
                reply->deleteLater();return;
            }
            QString clock=QString::fromUtf8(HoraCerta::horario(at.hour(),at.minute()).c_str());
            QString full=result;
            if(!full.endsWith('.') && !full.endsWith('!') && !full.endsWith('?'))full+='.';
            full+=" Hora certa na Catarina FM: "+clock+".";
            setHourPhrase(full,at,"Introducao criada pela IA. Horario acrescentado pelo Catarina TTS sem alterar os dados.");
            endGeneration("Hora Certa gerada com sucesso.",true);
            reply->deleteLater();
        });
    }

    void readData() {
        const bool firstLaunch = !QFile::exists(dataPath());
        QFile file(dataPath());
        if (file.open(QIODevice::ReadOnly)) {
            const QJsonDocument doc=QJsonDocument::fromJson(file.readAll());
            if (doc.isObject()) {
                auto root=doc.object();
                voices=root.value("locutores").toArray();
                programs=root.value("programas").toArray();
                commands=root.value("comandos").toArray();
                savedTexts=root.value("textosSalvos").toArray();
                config=root.value("config").toObject();
            }
        }
        if (!config.contains("modeloGemini")) config["modeloGemini"]="gemini-3.8-flash";
        if (!config.contains("modeloGeminiTTS")) config["modeloGeminiTTS"]="gemini-3.8-flash-tts";
        if (!config.contains("modeloOpenAI")) config["modeloOpenAI"]="gpt-6-astra";
        if (!config.contains("normalizarPico")) config["normalizarPico"]=true;
        if (!config.contains("picoDb")) config["picoDb"]=-1;
        if (!config.contains("mixVoice")) config["mixVoice"]=100;
        if (!config.contains("mixMusic")) config["mixMusic"]=20;
        if (!config.contains("mixDuck")) config["mixDuck"]=true;
        if (!config.contains("mixLoop")) config["mixLoop"]=true;
        if (!config.contains("mixFade")) config["mixFade"]=true;
        if (!config.contains("mixNormalize")) config["mixNormalize"]=true;
        if (!config.value("equipeRadio").isArray()) {
            config["equipeRadio"]=QJsonArray{
                QJsonObject{{"id","eq_luiz_martins"},{"nome","Luiz Antonio Martins"},
                            {"funcao","Locutor e apresentador"},{"programas","Bom Dia 87"}},
                QJsonObject{{"id","eq_ingrid_caetano"},{"nome","Ingrid Sbardelotto Caetano"},
                            {"funcao","Locutora e apresentadora"},{"programas","Chega Mais"}}
            };
        }

        // Sem atalhos de exemplo obrigatorios. O operador cadastra livremente
        // quantos comandos precisar. Cadastros existentes ficam preservados.
        baselineCommands_.clear();
        for(const auto& value:commands){
            const auto command=value.toObject();
            const QString id=command.value("id").toString();
            if(!id.isEmpty())baselineCommands_.insert(id,command);
        }
        Q_UNUSED(firstLaunch);
    }
    void writeData() {
        // Conciliacao por ID: o produtor pode permanecer aberto enquanto um
        // operador cria, atualiza ou exclui atalhos diretamente na botoneira.
        // Nao regravar uma copia obsoleta dos comandos e apagar essas alteracoes.
        QJsonArray diskCommands;
        QFile currentFile(dataPath());
        if(currentFile.exists()){
            if(!currentFile.open(QIODevice::ReadOnly)){
                QMessageBox::warning(this,"Falha ao salvar","Nao foi possivel ler o cadastro atual. Nenhum dado foi sobrescrito.");
                return;
            }
            QJsonParseError parse;
            const QByteArray diskBytes=currentFile.readAll();
            // Fecha a leitura antes de QSaveFile::commit(): no Windows o handle
            // aberto pode impedir a substituicao atomica do arquivo de cadastro.
            currentFile.close();
            const auto diskDocument=QJsonDocument::fromJson(diskBytes,&parse);
            if(parse.error!=QJsonParseError::NoError||!diskDocument.isObject()){
                QMessageBox::warning(this,"Falha ao salvar","Cadastro alterado e invalido. Nenhum dado foi sobrescrito.");
                return;
            }
            diskCommands=diskDocument.object().value("comandos").toArray();
        }
        QHash<QString,QJsonObject> onDisk;
        for(const auto& value:diskCommands){
            const auto o=value.toObject();
            const auto id=o.value("id").toString();
            if(!id.isEmpty())onDisk.insert(id,o);
        }
        QJsonArray merged;
        for(const auto& value:commands){
            const auto local=value.toObject();
            const auto id=local.value("id").toString();
            if(id.isEmpty()){merged.append(local);continue;}
            const bool known=baselineCommands_.contains(id);
            const bool localChanged=!known || local!=baselineCommands_.value(id);
            if(known && !localChanged){
                // Alterado ou excluido diretamente na botoneira: respeitar a gravacao nova.
                if(onDisk.contains(id))merged.append(onDisk.value(id));
            }else{
                // Edicao explicita feita nesta janela tem prioridade.
                merged.append(local);
            }
        }
        for(const auto& value:diskCommands){
            const auto external=value.toObject();
            const auto id=external.value("id").toString();
            // ID desconhecido nesta janela = comando novo criado na botoneira.
            if(!id.isEmpty() && !baselineCommands_.contains(id) && findIndex(merged,id)<0)
                merged.append(external);
        }
        const QJsonObject root{{"versao",8},{"locutores",voices},{"programas",programs},
                               {"comandos",merged},{"textosSalvos",savedTexts},{"config",config}};
        // Preserva o JSON original se a gravacao falhar e mostra a causa real.
        const QString target=dataPath();
        const QFileInfo info(target);
        if(!QDir().mkpath(info.absolutePath())){
            QMessageBox::warning(this,"Falha ao salvar",
                                 "Nao foi possivel acessar a pasta de dados TTS:\n"+info.absolutePath());
            return;
        }
        QSaveFile file(target);
        const QByteArray data=QJsonDocument(root).toJson(QJsonDocument::Indented);
        if(!file.open(QIODevice::WriteOnly)){
            QMessageBox::warning(this,"Falha ao salvar",
                                 "Nao foi possivel iniciar a gravacao do cadastro:\n"+file.errorString()+"\n\nArquivo: "+target);
            return;
        }
        if(file.write(data)!=data.size()){
            const QString reason=file.errorString();
            file.cancelWriting();
            QMessageBox::warning(this,"Falha ao salvar",
                                 "Nao foi possivel escrever o cadastro:\n"+reason+"\n\nArquivo: "+target);
            return;
        }
        if(!file.commit()){
            QMessageBox::warning(this,"Falha ao salvar",
                                 "Nao foi possivel concluir a gravacao do cadastro:\n"+file.errorString()+
                                 "\n\nUm arquivo aberto ou permissao do Windows pode impedir a substituicao.\nArquivo: "+target);
            return;
        }
        commands=merged;
        baselineCommands_.clear();
        for(const auto& value:commands){
            const auto command=value.toObject();
            const QString id=command.value("id").toString();
            if(!id.isEmpty())baselineCommands_.insert(id,command);
        }
    }
    static int findIndex(const QJsonArray& array, const QString& id) {
        for(int i=0;i<array.size();++i) if(array[i].toObject().value("id").toString()==id) return i;
        return -1;
    }
    static QJsonObject getItem(const QJsonArray& a, const QString& id) {
        int idx=findIndex(a,id); return idx<0?QJsonObject{}:a[idx].toObject();
    }
    static void setComboId(QComboBox* combo, const QString& id) {
        const int idx=combo->findData(id); combo->setCurrentIndex(idx>=0?idx:0);
    }
    static QWidget* makePage(QVBoxLayout*& layout) {
        auto* root=new QWidget; layout=new QVBoxLayout(root);layout->setContentsMargins(16,16,16,16);
        layout->setSpacing(12); return root;
    }
    static QLabel* heading(const QString& title) {
        auto* label=new QLabel(title); label->setObjectName("heading");return label;
    }
    static QLabel* hint(const QString& text) {
        auto* label=new QLabel(text); label->setObjectName("hint");label->setWordWrap(true);return label;
    }
    void buildUi() {
        tabs=new QTabWidget; setCentralWidget(tabs);
        makeVoiceTab();makeProgramTab();makeCommandTab();makeProductionTab();makeMixerTab();makeLibraryTab();makeConfigTab();makeHourTab();
    }
    void makeVoiceTab() {
        QVBoxLayout* outer; auto* page=makePage(outer);outer->addWidget(heading("Cadastro de locutores"));
        outer->addWidget(hint("Defina o nome e a voz do Google AI Studio. Nenhum locutor vem pre-cadastrado."));
        auto* split=new QHBoxLayout;outer->addLayout(split,1);
        voiceList=new QListWidget;voiceList->setMinimumWidth(260);split->addWidget(voiceList,1);
        auto* right=new QWidget;auto* v=new QVBoxLayout(right);split->addWidget(right,2);
        auto* form=new QFormLayout;
        voiceName=new QLineEdit;voiceName->setPlaceholderText("Nome do locutor");form->addRow("Nome:",voiceName);
        voiceGoogle=new QComboBox; voiceGoogle->setEditable(true);
        voiceGoogle->setInsertPolicy(QComboBox::NoInsert);
        voiceGoogle->addItems({"Zephyr","Puck","Charon","Kore","Fenrir","Leda","Orus","Aoede",
            "Callirrhoe","Autonoe","Enceladus","Iapetus","Umbriel","Algieba","Despina",
            "Erinome","Algenib","Rasalgethi","Laomedeia","Achernar","Alnilam","Schedar",
            "Gacrux","Pulcherrima","Achird","Zubenelgenubi","Vindemiatrix","Sadachbia",
            "Sadaltager","Sulafat"});
        voiceGoogle->setCurrentIndex(-1);voiceGoogle->setEditText("");
        form->addRow("Voz Google:",voiceGoogle);
        voiceProfile=new QLineEdit;voiceProfile->setPlaceholderText("Jovem, sotaque gaucho, estilo animado...");form->addRow("Perfil:",voiceProfile);
        voiceStyle=new QComboBox;Interpretacao::preencherEstilos(voiceStyle);form->addRow("Estilo padrao do locutor:",voiceStyle);
        voiceGain=new QSpinBox;voiceGain->setRange(50,150);voiceGain->setValue(100);voiceGain->setSuffix(" %");form->addRow("Ajuste de volume:",voiceGain);
        v->addLayout(form);v->addWidget(new QLabel("Instrucoes permanentes de interpretacao"));
        voiceInstruction=new QPlainTextEdit;voiceInstruction->setPlaceholderText("Como deve falar, ritmo, sotaque, intencao, pronuncias...");v->addWidget(voiceInstruction,1);
        auto* b=new QHBoxLayout;auto* fresh=new QPushButton("+ Novo locutor");auto* save=new QPushButton("Salvar locutor");
        auto* del=new QPushButton("Excluir");del->setObjectName("danger");auto* testVoice=new QPushButton("Salvar e testar voz");
        b->addWidget(fresh);b->addWidget(save);b->addWidget(testVoice);b->addWidget(del);v->addLayout(b);
        connect(voiceList,&QListWidget::currentItemChanged,this,[this](QListWidgetItem* current,QListWidgetItem*) {
            if(!current)return;
            selectedVoice=current->data(Qt::UserRole).toString();const auto o=getItem(voices,selectedVoice);
            voiceName->setText(o.value("nome").toString());voiceGoogle->setCurrentText(o.value("vozGoogle").toString());
            voiceProfile->setText(o.value("perfil").toString());voiceInstruction->setPlainText(o.value("instrucao").toString());
            Interpretacao::selecionar(voiceStyle,o.value("estiloTTS").toString("natural"));
            voiceGain->setValue(o.value("volume").toInt(100));
        });
        connect(fresh,&QPushButton::clicked,this,[this] {
            voiceList->clearSelection();voiceList->setCurrentRow(-1);selectedVoice.clear();
            voiceName->clear();voiceGoogle->setCurrentText("");voiceProfile->clear();voiceInstruction->clear();voiceGain->setValue(100);voiceStyle->setCurrentIndex(0);voiceName->setFocus();
        });
        connect(save,&QPushButton::clicked,this,[this] {
            if(voiceName->text().trimmed().isEmpty()||voiceGoogle->currentText().trimmed().isEmpty()) {
                QMessageBox::warning(this,"Campos obrigatorios","Informe o nome do locutor e a voz Google.");return;
            }
            if(selectedVoice.isEmpty())selectedVoice=newId();
            const QJsonObject o{{"id",selectedVoice},{"nome",voiceName->text().trimmed()},{"vozGoogle",voiceGoogle->currentText().trimmed()},
              {"perfil",voiceProfile->text()},{"instrucao",voiceInstruction->toPlainText()},{"estiloTTS",voiceStyle->currentData().toString()},{"volume",voiceGain->value()}};
            const int i=findIndex(voices,selectedVoice);if(i>=0)voices.replace(i,o);else voices.append(o);
            writeData();refreshAll();selectListId(voiceList,selectedVoice);
            statusBar()->showMessage("Locutor salvo com sucesso.",5000);
        });
        connect(testVoice,&QPushButton::clicked,this,[this,save]{
            save->click();
            if(selectedVoice.isEmpty())return;
            tabs->setCurrentIndex(3);
            setComboId(prodVoice,selectedVoice);
            createVoice(true);
        });
        connect(del,&QPushButton::clicked,this,[this] {
            const int idx=findIndex(voices,selectedVoice);if(idx<0)return;
            if(QMessageBox::question(this,"Excluir locutor","Deseja excluir este cadastro?")!=QMessageBox::Yes)return;
            voices.removeAt(idx);selectedVoice.clear();writeData();refreshAll();voiceName->clear();voiceGoogle->setCurrentText("");voiceProfile->clear();voiceInstruction->clear();
        });
        tabs->addTab(page,"Locutores");
    }
    void refreshProgramBlocks() {
        if(!programBlocksList)return;
        const QString previous=programBlocksList->currentItem()?
            programBlocksList->currentItem()->data(Qt::UserRole).toString():QString();
        QSignalBlocker guard(programBlocksList);
        programBlocksList->clear();
        if(selectedProgram.isEmpty())return;
        for(const auto& v:commands){
            const auto c=v.toObject();
            if(c.value("programaId").toString()!=selectedProgram)continue;
            auto* row=new QListWidgetItem(c.value("nome").toString()+
                (c.value("validadeAudio").toString("permanente")=="diario"?
                "  · diario":"  · permanente"));
            const QString id=c.value("id").toString();
            const auto bed=catarina::ttsbed::read(QSettings(),"block",id);
            row->setText(row->text()+(bed.mode=="custom"?QStringLiteral(" · trilha propria"):
                bed.mode=="off"?QStringLiteral(" · sem trilha"):QString()));
            row->setToolTip(bed.mode=="inherit"?QStringLiteral("Trilha herdada do programa"):catarina::ttsbed::describe(bed));
            row->setData(Qt::UserRole,id);
            programBlocksList->addItem(row);
        }
        selectListId(programBlocksList,previous);
    }
    // Separate playback settings: no changes to the signed voice command.
    bool editBedProfile(const QString& scope,const QString& id,QWidget* parent) {
        if(id.isEmpty())return false;
        QSettings settings;
        const auto old=catarina::ttsbed::read(settings,scope,id);
        QDialog dlg(parent);dlg.setWindowTitle("Trilha TTS — "+QString(scope=="program"?"programa":"bloco"));
        dlg.resize(540,280);
        auto* layout=new QVBoxLayout(&dlg);
        auto* form=new QFormLayout;
        auto* mode=new QComboBox(&dlg);
        mode->addItem(scope=="program"?"Herdar ajustes gerais":"Herdar programa", "inherit");
        mode->addItem("Trilha personalizada", "custom");mode->addItem("Sem trilha", "off");
        mode->setCurrentIndex(qMax(0,mode->findData(old.mode)));
        form->addRow("Modo:",mode);
        auto* path=new QLineEdit(old.path,&dlg);path->setPlaceholderText("Pasta (sorteio) ou arquivo fixo");
        form->addRow("Trilha:",path);
        auto* row=new QHBoxLayout;
        auto* folder=new QPushButton("Pasta de trilhas",&dlg);auto* file=new QPushButton("Trilha fixa",&dlg);
        row->addWidget(folder);row->addWidget(file);form->addRow(row);
        auto* level=new QSpinBox(&dlg);level->setRange(-42,0);level->setSuffix(" dB");level->setValue(old.db);
        auto* duck=new QSpinBox(&dlg);duck->setRange(0,30);duck->setSuffix(" dB");duck->setValue(old.duck);
        form->addRow("Volume:",level);form->addRow("Reducao durante a voz:",duck);
        layout->addLayout(form);
        auto* help=new QLabel("Ajustes de reproducao independentes da voz. Ducking 0 dB mantem o volume da trilha durante a fala. Nao precisa gerar o WAV novamente.",&dlg);
        help->setWordWrap(true);layout->addWidget(help);
        auto update=[=]{const bool on=mode->currentData().toString()=="custom";
            path->setEnabled(on);folder->setEnabled(on);file->setEnabled(on);level->setEnabled(on);duck->setEnabled(on);};
        connect(mode,qOverload<int>(&QComboBox::currentIndexChanged),&dlg,[=](int){update();});update();
        connect(folder,&QPushButton::clicked,&dlg,[&]{const auto p=QFileDialog::getExistingDirectory(&dlg,"Pasta de trilhas",path->text());if(!p.isEmpty())path->setText(p);});
        connect(file,&QPushButton::clicked,&dlg,[&]{const auto p=QFileDialog::getOpenFileName(&dlg,"Trilha fixa",path->text(),"Audio (*.mp3 *.wav *.flac *.ogg *.m4a *.aac)");if(!p.isEmpty())path->setText(p);});
        auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dlg);layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,&dlg,[&]{
            if(mode->currentData().toString()=="custom" && !QFileInfo::exists(path->text().trimmed())){
                QMessageBox::warning(&dlg,"Trilha","Escolha uma pasta ou arquivo existente.");return;}
            dlg.accept();});
        if(dlg.exec()!=QDialog::Accepted)return false;
        catarina::ttsbed::save(settings,scope,id,{mode->currentData().toString(),path->text().trimmed(),level->value(),duck->value()});
        if(settings.status()!=QSettings::NoError){QMessageBox::warning(parent,"Trilha","Nao foi possivel confirmar a gravacao dos ajustes.");return false;}
        return true;
    }
    void editProgramBlock(const QString& blockId={}) {
        if(selectedProgram.isEmpty()){
            QMessageBox::information(this,"Programa","Salve o nome do programa para adicionar blocos.");return;
        }
        const auto original=getItem(commands,blockId);
        QDialog dlg(this);dlg.setWindowTitle(blockId.isEmpty()?"Novo bloco do programa":"Editar bloco do programa");
        dlg.resize(560,450);
        auto* layout=new QVBoxLayout(&dlg);
        auto* label=new QLineEdit(original.value("nome").toString(),&dlg);
        label->setPlaceholderText("Nome livre: abertura, noticia, passagem, encerramento...");
        layout->addWidget(new QLabel("Nome do bloco",&dlg));layout->addWidget(label);
        auto* content=new QPlainTextEdit(&dlg);
        content->setPlainText(original.value("textoManual").toString());
        content->setPlaceholderText("Escreva o texto final ou deixe vazio para preparar depois.");
        layout->addWidget(new QLabel("Texto da locucao",&dlg));layout->addWidget(content,1);
        auto* prompt=new QPlainTextEdit(&dlg);
        prompt->setPlainText(original.value("prompt").toString());
        prompt->setPlaceholderText("Instrucoes opcionais para geracao do texto");
        auto* blockPromptRow=new QHBoxLayout;
        blockPromptRow->addWidget(new QLabel("Prompt / instrucoes (opcional)",&dlg));
        blockPromptRow->addStretch();
        blockPromptRow->addWidget(makeVariableMenu(prompt,&dlg));
        layout->addLayout(blockPromptRow);layout->addWidget(prompt,1);
        auto* voice=new QComboBox(&dlg);
        voice->addItem("Somente leitura / escolher voz depois",QString());
        for(const auto& entry:voices){
            const auto o=entry.toObject();
            voice->addItem(o.value("nome").toString(),o.value("id").toString());
        }
        if(!original.isEmpty())setComboId(voice,original.value("locutorId").toString());
        else if(voice->count()>1)voice->setCurrentIndex(1);
        layout->addWidget(new QLabel("Locutor para gerar voz",&dlg));layout->addWidget(voice);
        auto* daily=new QCheckBox("Conteudo diario: nunca usar audio antigo",&dlg);
        daily->setChecked(original.value("validadeAudio").toString()=="diario");
        layout->addWidget(daily);
        auto* actions=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dlg);
        actions->button(QDialogButtonBox::Save)->setText("SALVAR BLOCO");layout->addWidget(actions);
        connect(actions,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
        connect(actions,&QDialogButtonBox::accepted,&dlg,[&]{
            if(label->text().trimmed().isEmpty()){
                QMessageBox::information(&dlg,"Bloco sem nome","Informe o nome do bloco.");return;
            }
            dlg.accept();
        });
        if(dlg.exec()!=QDialog::Accepted)return;
        const QString id=blockId.isEmpty()?newId():blockId;
        QJsonObject updated=original;
        updated["id"]=id;
        updated["nome"]=label->text().trimmed();
        updated["codigoGrade"]=original.value("codigoGrade").toString().isEmpty()?
            QString("TTS_BLOCO_")+QString(id).remove('-').left(12).toUpper():
            original.value("codigoGrade").toString();
        updated["categoria"]="Programa";
        updated["programaId"]=selectedProgram;
        updated["locutorId"]=voice->currentData().toString();
        updated["modo"]="Programado";
        updated["validadeAudio"]=daily->isChecked()?"diario":"permanente";
        updated["textoManual"]=content->toPlainText().trimmed();
        updated["prompt"]=prompt->toPlainText().trimmed();
        updated["dataTexto"]=content->toPlainText().trimmed().isEmpty()?
            QString():QDate::currentDate().toString("yyyy-MM-dd");
        const int existing=findIndex(commands,id);
        if(existing>=0)commands.replace(existing,updated);else commands.append(updated);
        writeData();refreshAll();refreshProgramBlocks();
        statusBar()->showMessage("Bloco salvo como atalho TTS. Disponivel na botoneira.",6000);
    }
    QToolButton* makeVariableMenu(QPlainTextEdit* target,QWidget* parent){
        auto* btn=new QToolButton(parent);
        btn->setText("Variaveis do prompt  ▾");
        btn->setToolTip("Insira dados do relogio, da GRADE ou do cadastro da radio; as variaveis sao substituidas ao gerar o texto.");
        btn->setPopupMode(QToolButton::InstantPopup);
        btn->setStyleSheet("QToolButton {padding:3px 8px;background:#254866;border-radius:5px;color:#d5edff;}");
        auto* menu=new QMenu(btn);
        const auto section=[menu](const QString& name){auto* a=menu->addAction(name);a->setEnabled(false);};
        const auto add=[menu,target](const QString& key,const QString& description){
            auto* action=menu->addAction("{"+key+"}  -  "+description);
            QObject::connect(action,&QAction::triggered,target,[target,key]{
                target->insertPlainText("{"+key+"}");target->setFocus();
            });
        };
        section("DATA E RELOGIO");
        add("DATA_ATUAL","data de hoje");add("HORA_CERTA","relogio do Windows");
        add("HORA_PROGRAMADA","horario previsto na GRADE");
        menu->addSeparator();section("MUSICAS (QUANDO A GRADE INFORMAR)");
        add("MUSICA_ANTERIOR","musica anterior na playlist");
        add("PROXIMA_MUSICA","proxima musica na playlist");
        menu->addSeparator();section("REFRAO (AUDIO APOS A LOCUCAO)");
        for(const auto& token:QStringList{"@REFRAO","@REFRAO_PROXIMA","@REFRAO_ANTERIOR","@REFRAO(15)"}){
            auto* a=menu->addAction(token);QObject::connect(a,&QAction::triggered,target,[target,token]{target->insertPlainText(token);target->setFocus();});
        }

        menu->addSeparator();section("TEMPO (METEORED)");
        add("TEMPERATURA","temperatura estimada");add("TEMPO_ATUAL","condicao prevista");
        add("UMIDADE","umidade relativa");add("VENTO","velocidade do vento");
        add("FONTE_TEMPO","fonte meteorologica");add("HORARIO_PREVISAO","data e hora da previsao");add("CIDADE_PREVISAO","cidade da previsao Meteored");
        add("SENSACAO_TERMICA","sensacao termica");
        add("TEMPERATURA_MINIMA","temperatura minima");
        add("TEMPERATURA_MAXIMA","temperatura maxima");
        add("CHANCE_CHUVA","chance chuva");
        add("CHANCE_CHUVA_HOJE","chance chuva hoje");
        add("VOLUME_CHUVA","volume chuva");
        add("RAJADAS","rajadas");
        add("PRESSAO","pressao");
        add("INDICE_UV","indice uv");
        add("NASCER_SOL","nascer sol");
        add("POR_SOL","por sol");
        add("FASE_LUA","fase lua");
        add("PREVISAO_HOJE","previsao hoje");
        add("PREVISAO_AMANHA","previsao amanha");
        add("NEBULOSIDADE","nebulosidade");
        add("DIRECAO_VENTO","direcao vento");
        add("ILUMINACAO_LUA","iluminacao lua");
        menu->addSeparator();section("IDENTIDADE DA RADIO");
        add("NOME_RADIO","nome da radio");add("CHAMADA_RADIO","variar forma de citar a emissora");
        add("FREQUENCIA_RADIO","frequencia");add("SLOGAN_RADIO","slogan");
        add("WHATSAPP_RADIO","WhatsApp cadastrado");add("TELEFONE_RADIO","telefone");
        add("ENDERECO_RADIO","endereco");add("SITE_RADIO","site");
        add("INSTAGRAM_RADIO","Instagram");add("REDES_SOCIAIS_RADIO","redes sociais");
        menu->addSeparator();section("PROGRAMA / EQUIPE REAL");
        add("PROGRAMA","nome do programa");add("APRESENTADOR_PROGRAMA","apresentador real selecionado");
        add("FUNCAO_APRESENTADOR","funcao cadastrada");add("PERFIL_APRESENTADOR","perfil do apresentador");
        add("EQUIPE_RADIO","nomes da equipe cadastrada");
        menu->addSeparator();section("CONTEXTO MUSICAL DA GRADE");
        add("ULTIMAS_MUSICAS","ultimas cinco musicas programadas antes da fala");
        add("ULTIMAS_MUSICAS(10)","ultimas dez musicas programadas antes da fala");
        add("PROXIMAS_MUSICAS","proximas cinco musicas programadas");
        add("PROXIMAS_MUSICAS(10)","proximas dez musicas programadas");
        add("MUSICAS_ANTERIORES_BLOCO","musicas anteriores no bloco");
        add("MUSICAS_PROXIMO_BLOCO","musicas seguintes no bloco");
        add("TOP10_RANKING","ranking quando houver quatro falas e dez musicas");
        add("TOP10_10_A_6","decima a sexta");
        add("TOP10_5_A_1","quinta a primeira");
        add("TOP10_CAMPEA","primeira colocada");
        menu->addSeparator();section("AINDA NAO DISPONIVEIS AUTOMATICAMENTE");
        for(const auto& future:{"NOTICIAS_ATUAIS","DROPS_ATUAIS"}){
            auto* a=menu->addAction(QString(future)+" (integracao futura)");a->setEnabled(false);
        }
        btn->setMenu(menu);return btn;
    }
    void makeProgramTab() {
        QVBoxLayout* outer;auto* page=makePage(outer);outer->addWidget(heading("Cadastro de programas"));
        outer->addWidget(hint("Cada programa tem seus horarios, dias, instrucoes e texto de exemplo."));
        // REV6.6: poucos programas, muitas falas. As listas dividem a coluna
        // esquerda verticalmente; o operador pode ajustar a altura arrastando
        // a divisoria, sem perder espaco de edicao no painel da direita.
        auto* split=new QHBoxLayout;
        outer->addLayout(split,1);
        auto* lists=new QSplitter(Qt::Vertical,page);
        lists->setChildrenCollapsible(false);
        lists->setMinimumWidth(300);
        auto* programsGroup=new QGroupBox("Programas cadastrados",lists);
        auto* programsLayout=new QVBoxLayout(programsGroup);
        programList=new QListWidget(programsGroup);
        programList->setMinimumHeight(80);
        programList->setToolTip("Selecione um programa para listar suas falas logo abaixo.");
        programsLayout->addWidget(programList);
        lists->addWidget(programsGroup);
        auto* blocksGroup=new QGroupBox("Blocos / falas do programa selecionado",lists);
        auto* blocksLayout=new QVBoxLayout(blocksGroup);
        programBlocksList=new QListWidget(blocksGroup);
        programBlocksList->setMinimumHeight(160);
        programBlocksList->setToolTip("Cada bloco e um atalho reutilizavel que aparece na botoneira TTS. Duplo clique para editar.");
        blocksLayout->addWidget(programBlocksList,1);
        auto* blockActions=new QHBoxLayout;
        auto* addBlock=new QPushButton("+ BLOCO",blocksGroup);
        auto* editBlock=new QPushButton("EDITAR",blocksGroup);
        auto* removeBlock=new QPushButton("EXCLUIR",blocksGroup);
        blockActions->addWidget(addBlock);
        blockActions->addWidget(editBlock);
        blockActions->addWidget(removeBlock);
        auto* blockBed=new QPushButton("TRILHA",blocksGroup);
        blockBed->setToolTip("Trilha individual do bloco selecionado; nao altera a voz.");
        blockActions->addWidget(blockBed);
        connect(blockBed,&QPushButton::clicked,this,[this]{
            auto* item=programBlocksList->currentItem();
            if(!item){QMessageBox::information(this,"Trilha","Selecione um bloco salvo.");return;}
            if(editBedProfile("block",item->data(Qt::UserRole).toString(),this))refreshProgramBlocks();
        });
        blocksLayout->addLayout(blockActions);
        lists->addWidget(blocksGroup);
        lists->setStretchFactor(0,0);
        lists->setStretchFactor(1,1);
        lists->setSizes(QList<int>{150,550});
        split->addWidget(lists,1);
        auto* right=new QWidget;
        auto* v=new QVBoxLayout(right);
        split->addWidget(right,2);
        auto* f=new QFormLayout;programName=new QLineEdit;programName->setPlaceholderText("Ex.: Bom Dia 87");f->addRow("Programa:",programName);
        programStart=new QTimeEdit(QTime(8,0));programStart->setDisplayFormat("HH:mm");programEnd=new QTimeEdit(QTime(12,0));programEnd->setDisplayFormat("HH:mm");
        auto* times=new QHBoxLayout;times->addWidget(new QLabel("Inicio"));times->addWidget(programStart);times->addSpacing(20);times->addWidget(new QLabel("Fim"));times->addWidget(programEnd);
        v->addLayout(f);v->addLayout(times);
        programPresenter=new QComboBox;
        v->addWidget(new QLabel("Apresentador real deste programa (nao e a voz sintetica)"));
        v->addWidget(programPresenter);
        auto* programBedRow=new QHBoxLayout;
        auto* programBed=new QPushButton("TRILHA DO PROGRAMA",right);
        auto* programBedSummary=new QLabel("Herdar ajustes gerais",right);
        programBedSummary->setWordWrap(true);
        programBedRow->addWidget(programBed);programBedRow->addWidget(programBedSummary,1);
        v->addLayout(programBedRow);
        auto refreshBed=[this,programBedSummary]{
            QSettings s;const auto p=catarina::ttsbed::read(s,"program",selectedProgram);
            programBedSummary->setText(p.mode=="inherit"?QStringLiteral("Herdar ajustes gerais"):catarina::ttsbed::describe(p));
        };
        connect(programBed,&QPushButton::clicked,this,[this,refreshBed]{
            if(selectedProgram.isEmpty()){QMessageBox::information(this,"Trilha","Salve o programa primeiro.");return;}
            editBedProfile("program",selectedProgram,this);refreshBed();
        });

        auto* days=new QHBoxLayout;days->addWidget(new QLabel("Dias:"));
        for(const QString& name: {"Dom","Seg","Ter","Qua","Qui","Sex","Sab"}) {
            auto* c=new QCheckBox(name);weekChecks.append(c);days->addWidget(c);
        }days->addStretch();v->addLayout(days);
        // Blocos e acoes ja foram colocados abaixo da lista de programas, a esquerda.
        connect(addBlock,&QPushButton::clicked,this,[this]{editProgramBlock();});
        connect(editBlock,&QPushButton::clicked,this,[this]{
            if(programBlocksList->currentItem())editProgramBlock(
                programBlocksList->currentItem()->data(Qt::UserRole).toString());
        });
        connect(programBlocksList,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem* it){
            if(it)editProgramBlock(it->data(Qt::UserRole).toString());
        });
        connect(removeBlock,&QPushButton::clicked,this,[this]{
            if(!programBlocksList->currentItem())return;
            const QString id=programBlocksList->currentItem()->data(Qt::UserRole).toString();
            if(QMessageBox::question(this,"Excluir bloco","Excluir este bloco e seu atalho TTS? "
                "Ocorrencias na GRADE ficarao sem audio.")!=QMessageBox::Yes)return;
            const int index=findIndex(commands,id);
            if(index<0)return;
            commands.removeAt(index);writeData();refreshAll();refreshProgramBlocks();
        });
        auto* promptRow=new QHBoxLayout;
        promptRow->addWidget(new QLabel("Prompt padrao do programa"));
        promptRow->addStretch();
        programPrompt=new QPlainTextEdit;
        promptRow->addWidget(makeVariableMenu(programPrompt,right));
        v->addLayout(promptRow);v->addWidget(programPrompt,1);

        v->addWidget(new QLabel("Texto padrao como exemplo"));programExample=new QPlainTextEdit;v->addWidget(programExample,1);
        auto* vForm=new QFormLayout;programStyle=new QComboBox;
        Interpretacao::preencherEstilos(programStyle,true);vForm->addRow("Interpretacao padrao TTS:",programStyle);
        v->addLayout(vForm);
        v->addWidget(new QLabel("Instrucoes de VOZ do programa (nao sao faladas)"));
        programVoiceInstr=new QPlainTextEdit;
        programVoiceInstr->setPlaceholderText("Ex.: no Bom Dia 87, entradas vibrantes, musicais e descontraidas; encerramento com calor humano.");
        programVoiceInstr->setMaximumHeight(75);v->addWidget(programVoiceInstr);
        auto* buttons=new QHBoxLayout;auto* fresh=new QPushButton("+ Novo programa");auto* save=new QPushButton("Salvar programa");
        auto* del=new QPushButton("Excluir");del->setObjectName("danger");buttons->addWidget(fresh);buttons->addWidget(save);buttons->addWidget(del);v->addLayout(buttons);
        connect(programList,&QListWidget::currentItemChanged,this,[this,refreshBed](QListWidgetItem* item,QListWidgetItem*) {
            if(!item)return;selectedProgram=item->data(Qt::UserRole).toString();const QJsonObject o=getItem(programs,selectedProgram);
            programName->setText(o.value("nome").toString());
            setComboId(programPresenter,o.value("apresentadorId").toString());
            programStart->setTime(QTime::fromString(o.value("inicio").toString(),"HH:mm"));
            programEnd->setTime(QTime::fromString(o.value("fim").toString(),"HH:mm"));
            const QJsonArray a=o.value("dias").toArray();for(int i=0;i<weekChecks.size();++i)weekChecks[i]->setChecked(a.contains(QJsonValue(i)));
            programPrompt->setPlainText(o.value("prompt").toString());programExample->setPlainText(o.value("exemplo").toString());
            Interpretacao::selecionar(programStyle,o.value("estiloTTS").toString());
            programVoiceInstr->setPlainText(o.value("instrucaoVoz").toString());
            refreshProgramBlocks();refreshBed();
        });
        connect(fresh,&QPushButton::clicked,this,[this,refreshBed]{selectedProgram.clear();programList->setCurrentRow(-1);programName->clear();
            programStart->setTime(QTime(8,0));programEnd->setTime(QTime(12,0));for(auto* cb:weekChecks)cb->setChecked(false);
            programPrompt->clear();programExample->clear();programVoiceInstr->clear();programStyle->setCurrentIndex(0);
            programPresenter->setCurrentIndex(0);
            refreshProgramBlocks();refreshBed();programName->setFocus();});
        connect(save,&QPushButton::clicked,this,[this,refreshBed]{
            if(programName->text().trimmed().isEmpty()){QMessageBox::warning(this,"Falta nome","Informe o nome do programa.");return;}
            if(selectedProgram.isEmpty())selectedProgram=newId();QJsonArray days;
            for(int i=0;i<weekChecks.size();++i)if(weekChecks[i]->isChecked())days.append(i);
            const QJsonObject o{{"id",selectedProgram},{"nome",programName->text().trimmed()},
             {"inicio",programStart->time().toString("HH:mm")},{"fim",programEnd->time().toString("HH:mm")},
             {"dias",days},{"apresentadorId",programPresenter->currentData().toString()},
             {"prompt",programPrompt->toPlainText()},{"exemplo",programExample->toPlainText()},
             {"estiloTTS",programStyle->currentData().toString()},{"instrucaoVoz",programVoiceInstr->toPlainText()}};
            int idx=findIndex(programs,selectedProgram);if(idx>=0)programs.replace(idx,o);else programs.append(o);
            writeData();refreshAll();selectListId(programList,selectedProgram);
            refreshProgramBlocks();refreshBed();statusBar()->showMessage("Programa salvo. Adicione blocos livres abaixo.",5000);
        });
        connect(del,&QPushButton::clicked,this,[this,refreshBed]{const int i=findIndex(programs,selectedProgram);if(i<0)return;
            if(QMessageBox::question(this,"Excluir programa","Excluir este programa?")!=QMessageBox::Yes)return;
            programs.removeAt(i);selectedProgram.clear();writeData();refreshAll();refreshProgramBlocks();
            programName->clear();programPrompt->clear();programExample->clear();refreshBed();});
        tabs->addTab(page,"Programas");
    }
    void makeCommandTab() {
        QVBoxLayout* outer;auto* page=makePage(outer);
        outer->setSizeConstraint(QLayout::SetMinimumSize);
        outer->addWidget(heading("Biblioteca de prompts / comandos"));
        outer->addWidget(hint("Cadastre comandos reutilizaveis. Os dinamicos ligados a playlist terao dados reais somente na integracao futura."));
        auto* split=new QHBoxLayout;outer->addLayout(split,1);commandList=new QListWidget;commandList->setMinimumWidth(270);split->addWidget(commandList,1);
        auto* right=new QWidget;auto* v=new QVBoxLayout(right);
        v->setSizeConstraint(QLayout::SetMinimumSize);
        split->addWidget(right,2);
        auto* form=new QFormLayout;form->setVerticalSpacing(8);commandName=new QLineEdit;form->addRow("Nome do comando:",commandName);
        commandCategory=new QLineEdit;commandCategory->setPlaceholderText("Ex.: Programas, Noticias, Dinamicos");form->addRow("Categoria:",commandCategory);
        commandGradeCode=new QLineEdit;commandGradeCode->setPlaceholderText("TTS_AC_01 (codigo na GRADE / botoneira)");
        form->addRow("Codigo GRADE:",commandGradeCode);
        commandMode=new QComboBox;commandMode->addItems({"Dinamico","Programado","Modelo padrao"});form->addRow("Tipo:",commandMode);
        commandValidity=new QComboBox;
        commandValidity->addItem("Diario (so usa audio da data de hoje)","diario");
        commandValidity->addItem("Permanente (vinheta / spot / chamada)","permanente");
        form->addRow("Validade do audio:",commandValidity);
        commandVoice=new QComboBox;form->addRow("Locutor:",commandVoice);commandProgram=new QComboBox;form->addRow("Programa:",commandProgram);
        commandStyle=new QComboBox;Interpretacao::preencherEstilos(commandStyle,true);form->addRow("Interpretacao do comando:",commandStyle);
        v->addLayout(form);
        v->addWidget(new QLabel("Instrucoes especificas de VOZ deste comando"));
        commandVoiceInstr=new QPlainTextEdit;commandVoiceInstr->setMaximumHeight(67);
        commandVoiceInstr->setPlaceholderText("Ex.: anunciar musica com alegria; boletim policial com tom objetivo.");v->addWidget(commandVoiceInstr);
        auto* commandPromptTitle=new QHBoxLayout;
        commandPromptTitle->addWidget(new QLabel("Prompt / instrucoes da locucao"));
        commandPromptTitle->addStretch();
        commandPrompt=new QPlainTextEdit;
        commandPromptTitle->addWidget(makeVariableMenu(commandPrompt,right));
        v->addLayout(commandPromptTitle);

        commandPrompt->setPlaceholderText("Use {HORA_CERTA}, {DATA_ATUAL}. Dados da playlist serao integrados futuramente.");v->addWidget(commandPrompt,1);
        v->addWidget(new QLabel("Exemplo de texto"));commandExample=new QPlainTextEdit;v->addWidget(commandExample,1);
        v->addWidget(new QLabel("Texto atualizado para geracao da voz (edite para renovar o audio da GRADE)"));
        commandManualText=new QPlainTextEdit;
        commandManualText->setPlaceholderText("Escreva o texto final confirmado da noticia, drop ou locucao. Diario: precisa ser atualizado hoje; vazio nunca gera noticia antiga.");
        commandManualText->setMinimumHeight(78);
        v->addWidget(commandManualText,1);
        auto* btns=new QHBoxLayout;auto* fresh=new QPushButton("+ Novo comando");auto* save=new QPushButton("Salvar comando");
        auto* del=new QPushButton("Excluir");del->setObjectName("danger");auto* testText=new QPushButton("Salvar e testar texto");
        btns->addWidget(fresh);btns->addWidget(save);btns->addWidget(testText);btns->addWidget(del);v->addLayout(btns);
        connect(commandList,&QListWidget::currentItemChanged,this,[this](QListWidgetItem* it,QListWidgetItem*){
            if(!it)return;selectedCommand=it->data(Qt::UserRole).toString();const QJsonObject o=getItem(commands,selectedCommand);
            commandName->setText(o.value("nome").toString());commandCategory->setText(o.value("categoria").toString());
            commandMode->setCurrentText(o.value("modo").toString());setComboId(commandVoice,o.value("locutorId").toString());
            commandGradeCode->setText(o.value("codigoGrade").toString());
            setComboId(commandProgram,o.value("programaId").toString());
            commandPrompt->setPlainText(o.value("prompt").toString());commandExample->setPlainText(o.value("exemplo").toString());
            Interpretacao::selecionar(commandStyle,o.value("estiloTTS").toString());
            commandVoiceInstr->setPlainText(o.value("instrucaoVoz").toString());
            setComboId(commandValidity,o.value("validadeAudio").toString("diario"));
            commandManualText->setPlainText(o.value("textoManual").toString());
        });
        connect(fresh,&QPushButton::clicked,this,[this]{selectedCommand.clear();commandList->setCurrentRow(-1);commandName->clear();
           commandCategory->clear();commandGradeCode->clear();commandMode->setCurrentIndex(0);commandVoice->setCurrentIndex(0);commandProgram->setCurrentIndex(0);
           commandPrompt->clear();commandExample->clear();commandVoiceInstr->clear();commandManualText->clear();
           commandValidity->setCurrentIndex(0);commandStyle->setCurrentIndex(0);commandName->setFocus();});
        connect(save,&QPushButton::clicked,this,[this]{if(commandName->text().trimmed().isEmpty()){
            QMessageBox::warning(this,"Falta nome","Informe o nome do comando.");return;}
            if(selectedCommand.isEmpty())selectedCommand=newId();
            QString code=commandGradeCode->text().trimmed().toUpper();
            if(code.isEmpty())code="TTS_"+selectedCommand.left(8).toUpper();
            static const QRegularExpression validCode("^TTS_[A-Z0-9_]{3,28}$");
            if(!validCode.match(code).hasMatch()){
                QMessageBox::warning(this,"Codigo GRADE invalido","Use TTS_AC_01 ou outro codigo que comece com TTS_.");return;
            }
            for(const QJsonValue& value:commands){const auto existing=value.toObject();
                if(existing.value("codigoGrade").toString().compare(code,Qt::CaseInsensitive)==0&&
                   existing.value("id").toString()!=selectedCommand){
                    QMessageBox::warning(this,"Codigo duplicado","Ja existe comando com codigo: "+code);return;
                }
            }
            commandGradeCode->setText(code);
            QJsonObject o=getItem(commands,selectedCommand);
            o["codigoGrade"]=code;
            o["id"]=selectedCommand;o["nome"]=commandName->text().trimmed();
            o["categoria"]=commandCategory->text().trimmed();o["modo"]=commandMode->currentText();
            o["locutorId"]=commandVoice->currentData().toString();
            o["programaId"]=commandProgram->currentData().toString();
            o["prompt"]=commandPrompt->toPlainText();o["exemplo"]=commandExample->toPlainText();
            o["estiloTTS"]=commandStyle->currentData().toString();o["instrucaoVoz"]=commandVoiceInstr->toPlainText();
            const QString revised=commandManualText->toPlainText().trimmed();
            if(revised!=o.value("textoManual").toString().trimmed()) {
                o["dataTexto"]=revised.isEmpty()?QString():QDate::currentDate().toString("yyyy-MM-dd");
                o["atualizadoEm"]=QDateTime::currentDateTime().toString(Qt::ISODate);
            }
            o["textoManual"]=revised;
            o["validadeAudio"]=commandValidity->currentData().toString();
            const int idx=findIndex(commands,selectedCommand);if(idx>=0)commands.replace(idx,o);else commands.append(o);
            writeData();refreshAll();selectListId(commandList,selectedCommand);statusBar()->showMessage("Comando salvo.",5000);
        });
        connect(testText,&QPushButton::clicked,this,[this,save]{
            if(commandName->text().trimmed().isEmpty()){
                QMessageBox::warning(this,"Nome do prompt","Informe o nome do comando antes de testar.");return;
            }
            save->click();
            if(selectedCommand.isEmpty())return;
            if(isHourCommand(getItem(commands,selectedCommand))){
                loadHourCommand();tabs->setCurrentWidget(hourScroll);generateHourPhrase();
            } else {
                setComboId(prodCommand,selectedCommand);
                if(productionTitle->text().trimmed().isEmpty())productionTitle->setText(commandName->text().trimmed());
                tabs->setCurrentIndex(3);createText();
            }
        });
        connect(del,&QPushButton::clicked,this,[this]{const int idx=findIndex(commands,selectedCommand);if(idx<0)return;
            if(QMessageBox::question(this,"Excluir comando","Excluir este comando da biblioteca?")!=QMessageBox::Yes)return;
            commands.removeAt(idx);selectedCommand.clear();writeData();refreshAll();commandName->clear();commandPrompt->clear();commandExample->clear();commandManualText->clear();});
        auto* scroll=new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setWidget(page);
        tabs->addTab(scroll,"Prompts");
    }
    void makeProductionTab() {
        QVBoxLayout* v;auto* page=makePage(v);
        // Esta pagina contem muitos controles. Sua altura minima precisa ser
        // respeitada pelo Qt em vez de reduzir os QComboBox a linhas finas.
        // A rolagem vertical garante acesso em telas menores / DPI ampliado.
        v->setSizeConstraint(QLayout::SetMinimumSize);
        v->setSpacing(10);
        v->addWidget(heading("Produzir locucao / aviso / comercial"));
        v->addWidget(hint("Gere ou escreva um texto, de um nome para a locucao e salve. Exporte a voz em WAV, MP3 ou ambos."));
        auto* titleRow=new QHBoxLayout;
        productionTitle=new QLineEdit;productionTitle->setPlaceholderText("Nome da locucao, ex.: Comercial Super Cooper Natal");
        titleRow->addWidget(new QLabel("Nome da locucao:"));titleRow->addWidget(productionTitle,1);
        v->addLayout(titleRow);
        auto* savedRow=new QHBoxLayout;
        savedTextPicker=new QComboBox; savedTextPicker->setMinimumWidth(250);
        auto* newTextBtn=new QPushButton("Novo texto");
        auto* loadTextBtn=new QPushButton("Abrir salvo");
        auto* saveTextBtn=new QPushButton("Salvar texto");
        auto* deleteTextBtn=new QPushButton("Excluir salvo");deleteTextBtn->setObjectName("danger");
        savedRow->addWidget(new QLabel("Textos salvos:"));savedRow->addWidget(savedTextPicker,1);
        savedRow->addWidget(loadTextBtn);savedRow->addWidget(newTextBtn);savedRow->addWidget(saveTextBtn);savedRow->addWidget(deleteTextBtn);
        v->addLayout(savedRow);
        auto* form=new QFormLayout;
        form->setVerticalSpacing(9);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        prodProvider=new QComboBox;prodProvider->addItems({"Gemini","OpenAI"});form->addRow("Criar texto com:",prodProvider);
        prodCommand=new QComboBox;form->addRow("Prompt:",prodCommand);
        prodVoice=new QComboBox;form->addRow("Locutor:",prodVoice);v->addLayout(form);
        auto* actingForm=new QFormLayout;
        actingForm->setVerticalSpacing(9);
        actingForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        prodActingStyle=new QComboBox;Interpretacao::preencherEstilos(prodActingStyle,true);
        actingForm->addRow("Interpretacao da voz:",prodActingStyle);
        prodActingIntensity=new QSpinBox;prodActingIntensity->setRange(0,100);prodActingIntensity->setValue(60);prodActingIntensity->setSuffix(" %");
        actingForm->addRow("Expressividade:",prodActingIntensity);
        prodAllowLaugh=new QCheckBox("Permitir risadas espontaneas quando apropriado (nao forcadas)");
        actingForm->addRow("Humor:",prodAllowLaugh);
        // Qt nao pode diminuir os campos a ponto de ocultar o texto selecionado.
        for(QComboBox* combo : {prodProvider, prodCommand, prodVoice, prodActingStyle}) {
            combo->setMinimumHeight(34);
            combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        }
        prodActingIntensity->setMinimumHeight(34);
        prodActingIntensity->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        prodAllowLaugh->setMinimumHeight(30);
        v->addLayout(actingForm);
        auto* previewActing=new QPushButton("Conferir instrucoes enviadas ao Google");v->addWidget(previewActing);
        v->addWidget(new QLabel("Instrucoes de INTERPRETACAO desta locucao (nao serao faladas)"));
        prodVoiceInstruction=new QPlainTextEdit;
        prodVoiceInstruction->setMinimumHeight(84);
        prodVoiceInstruction->setMaximumHeight(120);
        prodVoiceInstruction->setPlaceholderText("Ex.: sorriso na voz, risada discreta apos a primeira frase, sem alterar as palavras.");
        v->addWidget(prodVoiceInstruction);
        v->addWidget(hint("Para risada no ponto escolhido, escreva <laugh> no texto da fala. A opcao de humor nao garante risadas espontaneas."));
        connect(previewActing,&QPushButton::clicked,this,[this]{
            const QJsonObject v=getItem(voices,prodVoice->currentData().toString());
            if(v.isEmpty()){QMessageBox::information(this,"Selecione um locutor","Escolha um locutor para visualizar as instrucoes.");return;}
            QDialog dialog(this);dialog.setWindowTitle("Instrucoes TTS enviadas ao Google");dialog.resize(760,460);
            auto* layout=new QVBoxLayout(&dialog);
            layout->addWidget(new QLabel("Este texto sera enviado como speech_metadata.style, separado da fala:"));
            auto* editor=new QPlainTextEdit(interpretacaoProduzir(v));editor->setReadOnly(true);
            layout->addWidget(editor,1);
            auto* close=new QPushButton("Fechar");layout->addWidget(close);
            connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
            dialog.exec();
        });
        auto* produceVariablesRow=new QHBoxLayout;
        produceVariablesRow->addWidget(new QLabel("Instrucoes adicionais para criar o texto (nao serao faladas)"));
        produceVariablesRow->addStretch();
        productionInstructions=new QPlainTextEdit;
        produceVariablesRow->addWidget(makeVariableMenu(productionInstructions,page));
        v->addLayout(produceVariablesRow);
        productionInstructions->setMinimumHeight(84);
        productionInstructions->setMaximumHeight(120);
        productionInstructions->setPlaceholderText("Ex.: Locucao de 30 segundos, tom alegre, mencione Sao Joao do Sul. Apenas instrucoes, nao o texto final.");
        v->addWidget(productionInstructions);
        v->addWidget(new QLabel("Texto final que sera falado (voce pode escrever ou revisar aqui)"));
        productionText=new QPlainTextEdit;productionText->setPlaceholderText("O texto gerado aparecera aqui. Para criar texto, escolha um prompt ou escreva instrucoes acima. Para gerar voz, escreva o texto falado neste campo.");
        productionText->setMinimumHeight(180);
        v->addWidget(productionText,1);
        auto* laughRow=new QHBoxLayout;
        auto* insertLaugh=new QPushButton("Inserir risada <laugh> no cursor");
        auto* insertPause=new QPushButton("Inserir pausa <short pause>");
        laughRow->addWidget(insertLaugh);laughRow->addWidget(insertPause);laughRow->addStretch();v->addLayout(laughRow);
        connect(insertLaugh,&QPushButton::clicked,this,[this]{
            QTextCursor cursor=productionText->textCursor();cursor.insertText(" <laugh> ");productionText->setTextCursor(cursor);
        });
        connect(insertPause,&QPushButton::clicked,this,[this]{
            QTextCursor cursor=productionText->textCursor();cursor.insertText(" <short pause> ");productionText->setTextCursor(cursor);
        });
        auto* buttons=new QHBoxLayout;generateTextButton=new QPushButton("Gerar texto");generateVoiceButton=new QPushButton("Gerar voz (Google)");
        auto* copy=new QPushButton("Copiar texto");buttons->addWidget(generateTextButton);buttons->addWidget(generateVoiceButton);buttons->addWidget(copy);v->addLayout(buttons);
        auto* mini=new QPushButton("ENVIAR TEXTO PARA MINI PLAYLIST / LEITURA",page);
        mini->setToolTip("Cria TXT separado na pasta LEITURA. Nao gera voz, nao toca e nao altera a GRADE.");
        v->addWidget(mini);
        connect(mini,&QPushButton::clicked,this,[this]{
            QString error;const auto path=createTtsMiniPlaylist(productionTitle->text(),productionText->toPlainText(),error);
            if(path.isEmpty()){QMessageBox::warning(this,"Mini playlist",error);return;}
            QMessageBox::information(this,"Mini playlist criada",QStringLiteral("TXT salvo em:\n%1\n\nNa Automacao, abra LEITURA, atualize a lista e configure vinhetas e trilha. Escolha leitura ao vivo ou associe uma voz WAV/MP3. Arraste o TXT para a GRADE.").arg(path));
        });
        auto* exportRow=new QHBoxLayout;
        productionFormat=new QComboBox;productionFormat->addItems({"WAV","MP3","WAV + MP3"});
        productionBitrate=new QComboBox;productionBitrate->addItems({"320","256","192"});
        exportRow->addWidget(new QLabel("Salvar voz como:"));exportRow->addWidget(productionFormat);
        exportRow->addWidget(new QLabel("MP3 (kbps):"));exportRow->addWidget(productionBitrate);exportRow->addStretch();v->addLayout(exportRow);
        productionStatus=hint("A voz so e gerada apos sua acao. A biblioteca da automacao nao sera modificada.");v->addWidget(productionStatus);
        generationStage=hint("Pronto para gerar.");v->addWidget(generationStage);
        auto* progressRow=new QHBoxLayout;
        generationProgress=new QProgressBar;generationProgress->setRange(0,100);generationProgress->setValue(0);
        generationProgress->setFormat("%p% da etapa atual");
        generationClock=new QLabel("00:00");cancelGenerationButton=new QPushButton("Cancelar");
        cancelGenerationButton->setEnabled(false);
        progressRow->addWidget(generationProgress,1);progressRow->addWidget(generationClock);progressRow->addWidget(cancelGenerationButton);
        v->addLayout(progressRow);
        elapsedTicker=new QTimer(this);elapsedTicker->setInterval(500);
        connect(elapsedTicker,&QTimer::timeout,this,[this]{
            if(!generationElapsed.isValid())return;
            qint64 seconds=generationElapsed.elapsed()/1000;
            generationClock->setText(QString("%1:%2").arg(seconds/60,2,10,QChar('0')).arg(seconds%60,2,10,QChar('0')));
        });
        v->addWidget(hint("Apos gerar a voz, ela fica disponivel na aba MIXAGEM para inserir uma trilha, ouvir e exportar. A normalizacao por pico nao substitui LUFS."));
        connect(copy,&QPushButton::clicked,this,[this]{QApplication::clipboard()->setText(productionText->toPlainText());});
        connect(prodCommand,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int index){
            if(index<1)return;const QJsonObject cmd=getItem(commands,prodCommand->itemData(index).toString());
            if(productionTitle->text().trimmed().isEmpty())productionTitle->setText(cmd.value("nome").toString());
            const QString voiceId=cmd.value("locutorId").toString();if(!voiceId.isEmpty())setComboId(prodVoice,voiceId);
        });
        connect(newTextBtn,&QPushButton::clicked,this,[this]{
            selectedTextId.clear();savedTextPicker->setCurrentIndex(0);
            productionTitle->clear();productionText->clear();productionInstructions->clear();
            prodVoiceInstruction->clear();prodActingStyle->setCurrentIndex(0);
            prodActingIntensity->setValue(60);prodAllowLaugh->setChecked(false);
            productionTitle->setFocus();
        });
        connect(saveTextBtn,&QPushButton::clicked,this,[this]{saveCurrentText();});
        connect(loadTextBtn,&QPushButton::clicked,this,[this]{loadSavedText(savedTextPicker->currentData().toString());});
        connect(deleteTextBtn,&QPushButton::clicked,this,[this]{
            const QString id=savedTextPicker->currentData().toString();const int idx=findIndex(savedTexts,id);
            if(idx<0)return;
            if(QMessageBox::question(this,"Excluir texto","Excluir este texto salvo? Os arquivos de audio nao serao apagados.")!=QMessageBox::Yes)return;
            savedTexts.removeAt(idx);if(selectedTextId==id)selectedTextId.clear();writeData();refreshSavedTexts();
        });
        connect(cancelGenerationButton,&QPushButton::clicked,this,[this]{if(activeReply)activeReply->abort();});
        connect(generateTextButton,&QPushButton::clicked,this,[this]{createText();});
        connect(generateVoiceButton,&QPushButton::clicked,this,[this]{createVoice();});
        auto* productionScroll=new QScrollArea;
        productionScroll->setFrameShape(QFrame::NoFrame);
        productionScroll->setWidgetResizable(true);
        productionScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        productionScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        productionScroll->setWidget(page);
        tabs->addTab(productionScroll,"Produzir");
    }
    void refreshSavedTexts() {
        if(savedTextPicker){
            const QString previous=savedTextPicker->currentData().toString();
            QSignalBlocker lock(savedTextPicker);savedTextPicker->clear();savedTextPicker->addItem("Escolha um texto...",QString());
            for(const QJsonValue& val:savedTexts){const auto o=val.toObject();savedTextPicker->addItem(o.value("titulo").toString(),o.value("id").toString());}
            setComboId(savedTextPicker,previous);
        }
        if(savedLibraryList){
            savedLibraryList->clear();
            for(const QJsonValue& val:savedTexts){const auto o=val.toObject();
                auto* item=new QListWidgetItem(o.value("titulo").toString());
                item->setData(Qt::UserRole,o.value("id").toString());savedLibraryList->addItem(item);
            }
        }
    }
    void loadSavedText(const QString& id) {
        const auto o=getItem(savedTexts,id);if(o.isEmpty())return;
        selectedTextId=id;productionTitle->setText(o.value("titulo").toString());
        productionText->setPlainText(o.value("texto").toString());
        productionInstructions->setPlainText(o.value("instrucoes").toString());
        prodVoiceInstruction->setPlainText(o.value("instrucaoVoz").toString());
        Interpretacao::selecionar(prodActingStyle,o.value("estiloTTS").toString());
        prodActingIntensity->setValue(o.value("intensidadeTTS").toInt(60));
        prodAllowLaugh->setChecked(o.value("permitirRisadas").toBool(false));
        setComboId(prodVoice,o.value("locutorId").toString());
        setComboId(prodCommand,o.value("comandoId").toString());
        setComboId(savedTextPicker,id);tabs->setCurrentIndex(3);
    }
    bool saveCurrentText() {
        const QString title=productionTitle->text().trimmed();
        if(title.isEmpty()) {QMessageBox::warning(this,"Nome obrigatorio","Informe o nome da locucao antes de salvar.");return false;}
        if(productionText->toPlainText().trimmed().isEmpty()) {
            QMessageBox::warning(this,"Texto vazio","Escreva ou gere um texto antes de salvar.");return false;
        }
        if(selectedTextId.isEmpty())selectedTextId=newId();
        const QJsonObject o{{"id",selectedTextId},{"titulo",title},{"texto",productionText->toPlainText()},
              {"instrucoes",productionInstructions->toPlainText()},
              {"instrucaoVoz",prodVoiceInstruction->toPlainText()},
              {"estiloTTS",prodActingStyle->currentData().toString()},
              {"intensidadeTTS",prodActingIntensity->value()},
              {"permitirRisadas",prodAllowLaugh->isChecked()},
              {"locutorId",prodVoice->currentData().toString()},
              {"comandoId",prodCommand->currentData().toString()},
              {"alteradoEm",QDateTime::currentDateTime().toString(Qt::ISODate)}};
        const int i=findIndex(savedTexts,selectedTextId);
        if(i>=0)savedTexts.replace(i,o);else savedTexts.append(o);
        writeData();refreshSavedTexts();setComboId(savedTextPicker,selectedTextId);
        statusBar()->showMessage("Texto salvo: "+title,5000);return true;
    }
    void setGenerationStep(const QString& stage,int percentage=-1) {
        if(!generationProgress)return;
        generationStage->setText(stage);
        if(percentage<0){generationProgress->setRange(0,0);generationProgress->setFormat("Aguardando API...");}
        else {generationProgress->setRange(0,100);generationProgress->setValue(qBound(0,percentage,100));generationProgress->setFormat("%p% - etapa atual");}
    }
    void beginGeneration(const QString& msg) {
        generationElapsed.start();generationClock->setText("00:00");elapsedTicker->start();
        cancelGenerationButton->setEnabled(true);setGenerationStep(msg);
    }
    void endGeneration(const QString& msg,bool success) {
        elapsedTicker->stop();activeReply.clear();cancelGenerationButton->setEnabled(false);
        setGenerationStep(msg,success?100:0);
    }
    void trackReply(QNetworkReply* reply,const QString& kind) {
        activeReply=reply;beginGeneration("Enviando requisicao de "+kind+"...");
        connect(reply,&QNetworkReply::uploadProgress,this,[this,reply](qint64 sent,qint64 total){
            if(activeReply!=reply)return;
            if(total>0 && sent<total)setGenerationStep("Enviando dados para a API...",int(sent*100/total));
            else setGenerationStep("Aguardando a geracao na API...");
        });
        connect(reply,&QNetworkReply::downloadProgress,this,[this,reply](qint64 current,qint64 total){
            if(activeReply!=reply)return;
            if(total>0)setGenerationStep("Recebendo resposta da API...",int(current*100/total));
            else setGenerationStep("Recebendo resposta da API...");
        });
    }
    void encodeMp3(const QString& wavPath,const QString& targetPath,int kbps,
                   std::function<void(bool,QString)> completed,
                   std::function<void(int,QString)> progress) {
        if(encoderProcess){completed(false,"Uma codificacao MP3 ja esta em andamento.");return;}
        const QString ffmpeg=ffmpegLocation();
        if(ffmpeg.isEmpty()){
            completed(false,"FFmpeg nao encontrado. Instale FFmpeg ou coloque ffmpeg.exe na pasta do CatarinaTTS.exe. O WAV continua disponivel.");return;
        }
        if(QFileInfo::exists(targetPath)) {
            if(QMessageBox::question(this,"Arquivo existente","Substituir o MP3 existente?\n"+targetPath)!=QMessageBox::Yes){
                completed(false,"Exportacao MP3 cancelada.");return;
            }
        }
        encoderDurationMs_=wavLengthMs(wavPath);
        encoderOutput_.clear();
        const QString partial=targetPath+".part.mp3";
        QFile::remove(partial);
        auto* proc=new QProcess(this);encoderProcess=proc;
        proc->setProgram(ffmpeg);
        proc->setArguments({"-hide_banner","-loglevel","error","-y","-i",wavPath,
           "-vn","-codec:a","libmp3lame","-b:a",QString::number(kbps)+"k",
           "-progress","pipe:1","-nostats",partial});
        connect(proc,&QProcess::readyReadStandardOutput,this,[this,proc,progress]{
            const QString data=QString::fromUtf8(proc->readAllStandardOutput());
            const QStringList lines=data.split('\n');
            for(const QString& line:lines){
                if(line.startsWith("out_time_us=") && encoderDurationMs_>0){
                    bool ok=false;const auto micro=line.mid(12).trimmed().toLongLong(&ok);
                    if(ok && progress)progress(qBound(0,int(micro/1000*100/encoderDurationMs_),99),"Codificando MP3...");
                }
            }
        });
        connect(proc,&QProcess::readyReadStandardError,this,[this,proc]{
            encoderOutput_+=proc->readAllStandardError().right(2048);
        });
        connect(proc,&QProcess::finished,this,[this,proc,partial,targetPath,completed,progress](int code,QProcess::ExitStatus status){
            encoderOutput_+=proc->readAllStandardError();
            encoderProcess.clear();proc->deleteLater();
            if(status!=QProcess::NormalExit || code!=0 || !QFileInfo::exists(partial)){
                QFile::remove(partial);completed(false,"Falha FFmpeg: "+QString::fromUtf8(encoderOutput_.right(600)));return;
            }
            if(QFileInfo::exists(targetPath) && !QFile::remove(targetPath)){
                completed(false,"Nao foi possivel substituir o MP3 existente.");return;
            }
            if(!QFile::rename(partial,targetPath)){
                completed(false,"Nao foi possivel finalizar o MP3.");return;
            }
            if(progress)progress(100,"MP3 exportado.");
            completed(true,"MP3 salvo em: "+targetPath);
        });
        connect(proc,&QProcess::errorOccurred,this,[this,proc](QProcess::ProcessError){
            encoderOutput_+=proc->errorString().toUtf8();
        });
        if(progress)progress(0,"Iniciando FFmpeg...");
        proc->start();
    }
    void makeMixerTab() {
        QVBoxLayout* v;auto* page=makePage(v);
        v->addWidget(heading("Producao de comerciais com trilha"));
        v->addWidget(hint("Grave a voz na aba Produzir ou escolha um WAV/MP3 do computador. Misture localmente: nao consome creditos de API."));
        auto* voiceRow=new QHBoxLayout;
        mixVoicePath=new QLineEdit;mixVoicePath->setReadOnly(true);mixVoicePath->setPlaceholderText("Selecione a voz gravada (WAV ou MP3)");
        auto* voiceBrowse=new QPushButton("Escolher voz...");auto* voiceListen=new QPushButton("Ouvir voz");
        voiceRow->addWidget(mixVoicePath,1);voiceRow->addWidget(voiceBrowse);voiceRow->addWidget(voiceListen);
        v->addWidget(new QLabel("Locucao / comercial (arquivo da voz)"));v->addLayout(voiceRow);
        voiceWave=new WaveformView;v->addWidget(voiceWave);
        connect(mixVoicePath,&QLineEdit::textChanged,voiceWave,&WaveformView::setAudioFile);
        voiceWave->onSeek([this](qint64 ms){playFile(voiceWave->audioFile());mediaPlayer->setPosition(ms);});
        auto* musicRow=new QHBoxLayout;
        mixMusicPath=new QLineEdit;mixMusicPath->setReadOnly(true);mixMusicPath->setPlaceholderText("Selecione uma trilha (opcional)");
        auto* musicBrowse=new QPushButton("Escolher trilha...");auto* musicRemove=new QPushButton("Sem trilha");
        musicRow->addWidget(mixMusicPath,1);musicRow->addWidget(musicBrowse);musicRow->addWidget(musicRemove);
        v->addWidget(new QLabel("Trilha de fundo (MP3 ou WAV)"));v->addLayout(musicRow);
        musicWave=new WaveformView;v->addWidget(musicWave);
        connect(mixMusicPath,&QLineEdit::textChanged,musicWave,&WaveformView::setAudioFile);
        musicWave->onSeek([this](qint64 ms){playFile(musicWave->audioFile());mediaPlayer->setPosition(ms);});
        auto* sliders=new QGridLayout;
        mixVoiceVolume=new QSlider(Qt::Horizontal);mixVoiceVolume->setRange(0,150);mixVoiceVolume->setValue(config.value("mixVoice").toInt(100));
        mixMusicVolume=new QSlider(Qt::Horizontal);mixMusicVolume->setRange(0,100);mixMusicVolume->setValue(config.value("mixMusic").toInt(20));
        mixVoiceLabel=new QLabel(QString::number(mixVoiceVolume->value())+" %");mixMusicLabel=new QLabel(QString::number(mixMusicVolume->value())+" %");
        sliders->addWidget(new QLabel("Volume da voz"),0,0);sliders->addWidget(mixVoiceVolume,0,1);sliders->addWidget(mixVoiceLabel,0,2);
        sliders->addWidget(new QLabel("Volume da trilha"),1,0);sliders->addWidget(mixMusicVolume,1,1);sliders->addWidget(mixMusicLabel,1,2);
        v->addLayout(sliders);
        mixDucking=new QCheckBox("Reduzir trilha automaticamente durante a fala (ducking)");mixDucking->setChecked(config.value("mixDuck").toBool(true));
        mixLoop=new QCheckBox("Repetir trilha curta ate acabar a locucao");mixLoop->setChecked(config.value("mixLoop").toBool(true));
        mixFade=new QCheckBox("Fade-in e fade-out na trilha");mixFade->setChecked(config.value("mixFade").toBool(true));
        mixNormalize=new QCheckBox("Normalizar pico da voz antes da mixagem (ganho maximo 4x)");mixNormalize->setChecked(config.value("mixNormalize").toBool(true));
        v->addWidget(mixDucking);v->addWidget(mixLoop);v->addWidget(mixFade);v->addWidget(mixNormalize);
        auto* toolbar=new QHBoxLayout;
        mixPreview=new QPushButton("Mixar e ouvir");mixExport=new QPushButton("Exportar audio final");
        auto* stop=new QPushButton("Parar audio");
        toolbar->addWidget(mixPreview);toolbar->addWidget(mixExport);toolbar->addWidget(stop);toolbar->addStretch();v->addLayout(toolbar);
        auto* formatRow=new QHBoxLayout;
        mixExportFormat=new QComboBox;mixExportFormat->addItems({"WAV","MP3","WAV + MP3"});
        mixBitrate=new QComboBox;mixBitrate->addItems({"320","256","192"});
        formatRow->addWidget(new QLabel("Formato do comercial:"));formatRow->addWidget(mixExportFormat);
        formatRow->addWidget(new QLabel("MP3 (kbps):"));formatRow->addWidget(mixBitrate);formatRow->addStretch();
        v->addLayout(formatRow);
        mixProgress=new QProgressBar;mixProgress->setRange(0,100);mixProgress->setValue(0);
        mixProgress->setFormat("%p% da etapa atual");v->addWidget(mixProgress);
        mixStatus=hint("Sem mixagem em andamento. Para testar, use qualquer voz WAV e trilha MP3/WAV.");v->addWidget(mixStatus);
        v->addWidget(new QLabel("Onda da mixagem final (clique para ouvir em um ponto):"));
        finalWave=new WaveformView;v->addWidget(finalWave);
        finalWave->onSeek([this](qint64 ms){playFile(finalWave->audioFile());mediaPlayer->setPosition(ms);});
        v->addWidget(hint("WAV: estereo 44,1 kHz/16 bits, pico ate -1 dBFS. MP3: codificado pelo FFmpeg instalado no Windows. Normalizacao por pico nao equivale a LUFS."));
        v->addStretch();
        connect(voiceBrowse,&QPushButton::clicked,this,[this]{
            const auto p=QFileDialog::getOpenFileName(this,"Escolher locucao",QStandardPaths::writableLocation(QStandardPaths::MusicLocation),"Audio (*.wav *.mp3 *.flac *.ogg)");
            if(!p.isEmpty())mixVoicePath->setText(p);
        });
        connect(musicBrowse,&QPushButton::clicked,this,[this]{
            const auto p=QFileDialog::getOpenFileName(this,"Escolher trilha",QStandardPaths::writableLocation(QStandardPaths::MusicLocation),"Audio (*.wav *.mp3 *.flac *.ogg)");
            if(!p.isEmpty())mixMusicPath->setText(p);
        });
        connect(musicRemove,&QPushButton::clicked,this,[this]{mixMusicPath->clear();});
        connect(voiceListen,&QPushButton::clicked,this,[this]{
            if(!QFileInfo::exists(mixVoicePath->text())){QMessageBox::information(this,"Selecione a voz","Escolha um arquivo de locucao existente.");return;}
            playFile(mixVoicePath->text());
        });
        connect(stop,&QPushButton::clicked,mediaPlayer,&QMediaPlayer::stop);
        connect(mixVoiceVolume,&QSlider::valueChanged,this,[this](int n){mixVoiceLabel->setText(QString::number(n)+" %");config["mixVoice"]=n;writeData();});
        connect(mixMusicVolume,&QSlider::valueChanged,this,[this](int n){mixMusicLabel->setText(QString::number(n)+" %");config["mixMusic"]=n;writeData();});
        const auto changed=[this]{
            config["mixDuck"]=mixDucking->isChecked();config["mixLoop"]=mixLoop->isChecked();
            config["mixFade"]=mixFade->isChecked();config["mixNormalize"]=mixNormalize->isChecked();writeData();
        };
        connect(mixDucking,&QCheckBox::toggled,this,[changed](bool){changed();});
        connect(mixLoop,&QCheckBox::toggled,this,[changed](bool){changed();});
        connect(mixFade,&QCheckBox::toggled,this,[changed](bool){changed();});
        connect(mixNormalize,&QCheckBox::toggled,this,[changed](bool){changed();});
        connect(mixPreview,&QPushButton::clicked,this,[this]{
            // nome unico evita sobrescrita de arquivo que esteja em uso na pre-escuta
            const QString file=QDir(QDir::tempPath()).filePath("catarina_tts_previa_"+newId()+".wav");
            runMix(file,true);
        });
        connect(mixExport,&QPushButton::clicked,this,[this]{
            if(!QFileInfo::exists(mixVoicePath->text())){QMessageBox::warning(this,"Selecione a voz","Escolha a voz antes de exportar.");return;}
            const int format=mixExportFormat->currentIndex();
            if(format!=0 && ffmpegLocation().isEmpty()){
                QMessageBox::warning(this,"FFmpeg necessario","A exportacao MP3 utiliza FFmpeg. Instale FFmpeg e reinicie o programa, ou escolha WAV.");return;
            }
            QString name=productionTitle->text().trimmed();
            if(name.isEmpty())name=QFileInfo(mixVoicePath->text()).completeBaseName();
            const QString initial=QStandardPaths::writableLocation(QStandardPaths::MusicLocation)+"/"+safeFilename(name)+(format==1?".mp3":".wav");
            QString file=QFileDialog::getSaveFileName(this,"Salvar audio final",initial,"Arquivos de audio (*.wav *.mp3)");
            if(file.isEmpty())return;
            const QString stem=chosenStem(file);
            const QString wav=(format==1)?QDir(QDir::tempPath()).filePath("catarina_tts_mix_"+newId()+".wav"):stem+".wav";
            const QString mp3=(format==0)?QString{}:stem+".mp3";
            if(!mp3.isEmpty() && (QFileInfo(mp3).absoluteFilePath()==QFileInfo(mixVoicePath->text()).absoluteFilePath()
                || QFileInfo(mp3).absoluteFilePath()==QFileInfo(mixMusicPath->text()).absoluteFilePath())){
                QMessageBox::warning(this,"Arquivo original","Escolha outro destino para nao sobrescrever voz ou trilha.");return;
            }
            if(format!=1 && QFileInfo::exists(wav) &&
                  QMessageBox::question(this,"Arquivo existente","Substituir WAV existente?\n"+wav)!=QMessageBox::Yes)return;
            runMix(wav,false,mp3,format==1,mixBitrate->currentText().toInt());
        });
        tabs->addTab(page,"Mixagem / Comercial");
    }
    void playFile(const QString& path) {
        mediaPlayer->stop();
        mediaPlayer->setSource(QUrl::fromLocalFile(path));
        mediaPlayer->play();
    }
    void runMix(const QString& output,bool preview,const QString& mp3Path={},bool removeWav=false,int kbps=320) {
        if(mixer->busy()){QMessageBox::information(this,"Mixagem","Aguarde a mixagem atual terminar.");return;}
        if(!QFileInfo::exists(mixVoicePath->text())){QMessageBox::warning(this,"Falta voz","Selecione um arquivo de voz valido.");return;}
        MixSettings settings;
        settings.voiceFile=mixVoicePath->text();settings.musicFile=mixMusicPath->text();settings.outputFile=output;
        auto samePath=[&](const QString& a,const QString& b){
            return QDir::cleanPath(QFileInfo(a).absoluteFilePath()).compare(QDir::cleanPath(QFileInfo(b).absoluteFilePath()),Qt::CaseInsensitive)==0;
        };
        if(samePath(settings.voiceFile,output) || (!settings.musicFile.isEmpty() && samePath(settings.musicFile,output))){
            QMessageBox::warning(this,"Destino invalido","Nao sobrescreva a voz original nem a trilha.");return;
        }
        settings.voiceGain=mixVoiceVolume->value()/100.0;settings.musicGain=mixMusicVolume->value()/100.0;
        settings.normalizeVoice=mixNormalize->isChecked();settings.ducking=mixDucking->isChecked();
        settings.loopMusic=mixLoop->isChecked();settings.fadeMusic=mixFade->isChecked();
        mixPreview->setEnabled(false);mixExport->setEnabled(false);
        mixProgress->setRange(0,0);mixStatus->setText("Decodificando voz e trilha...");
        mixer->begin(settings,[this,preview,output,mp3Path,removeWav,kbps](bool ok, const QString& message){
            mixStatus->setText(message);
            if(!ok){mixPreview->setEnabled(true);mixExport->setEnabled(true);mixProgress->setRange(0,100);mixProgress->setValue(0);
                QMessageBox::warning(this,"Falha na mixagem",message);return;}
            finalWave->setAudioFile(output);
            if(preview){
                mixPreview->setEnabled(true);mixExport->setEnabled(true);
                mixProgress->setRange(0,100);mixProgress->setValue(100);
                mediaPlayer->stop();if(!lastPreview.isEmpty())QFile::remove(lastPreview);
                lastPreview=output;playFile(output);return;
            }
            auto finishExport=[this,output,mp3Path,removeWav](bool success,const QString& msg){
                mixPreview->setEnabled(true);mixExport->setEnabled(true);
                mixProgress->setRange(0,100);mixProgress->setValue(success?100:0);
                mixStatus->setText(msg);
                if(!success){QMessageBox::warning(this,"Falha no MP3",msg+"\nO WAV intermediario permanece em: "+output);return;}
                if(removeWav) {finalWave->setAudioFile(mp3Path);QFile::remove(output);}
                const QString result=mp3Path.isEmpty()?output:mp3Path;
                statusBar()->showMessage("Exportado: "+result,12000);
                if(QMessageBox::question(this,"Audio exportado","Arquivo pronto:\n"+result+"\n\nOuvir agora?",QMessageBox::Yes|QMessageBox::No)==QMessageBox::Yes)playFile(result);
            };
            if(mp3Path.isEmpty()){finishExport(true,"WAV final salvo em: "+output);return;}
            encodeMp3(output,mp3Path,kbps,finishExport,[this](int percent,const QString& stage){
                mixProgress->setRange(0,100);mixProgress->setValue(percent);mixStatus->setText(stage);
            });
        },[this](int percent,const QString& stage){
            mixStatus->setText(stage);
            if(stage.startsWith("Decodificando"))mixProgress->setRange(0,0);
            else {mixProgress->setRange(0,100);mixProgress->setValue(percent);}
        });
    }
    void makeLibraryTab() {
        QVBoxLayout* v;auto* page=makePage(v);v->addWidget(heading("Biblioteca TTS - simulacao da aba futura"));
        v->addWidget(hint("Esta tela representa a futura aba na Biblioteca de Audios do Catarina Automacao FM. Nesta etapa, continua independente."));
        libraryList=new QListWidget;v->addWidget(libraryList,1);
        auto* choose=new QPushButton("Usar comando selecionado em Produzir");v->addWidget(choose);
        v->addWidget(new QLabel("Textos de locucao salvos pelo nome:"));
        savedLibraryList=new QListWidget;savedLibraryList->setMaximumHeight(180);v->addWidget(savedLibraryList);
        auto* openText=new QPushButton("Abrir texto selecionado em Produzir");v->addWidget(openText);
        connect(openText,&QPushButton::clicked,this,[this]{
            if(savedLibraryList->currentItem())loadSavedText(savedLibraryList->currentItem()->data(Qt::UserRole).toString());
        });
        connect(choose,&QPushButton::clicked,this,[this]{
            if(!libraryList->currentItem())return;
            const QString id=libraryList->currentItem()->data(Qt::UserRole).toString();
            const QJsonObject cmd=getItem(commands,id);
            if(isHourCommand(cmd)) { loadHourCommand();tabs->setCurrentWidget(hourScroll); }
            else {setComboId(prodCommand,id);tabs->setCurrentIndex(3);}
        });
        tabs->addTab(page,"Biblioteca TTS");
    }
    void makeConfigTab() {
        QVBoxLayout* v;auto* page=makePage(v);page->setObjectName("apis");v->addWidget(heading("APIs, modelos e exportação"));
        v->addWidget(hint("As chaves sao armazenadas no Gerenciador de Credenciais do Windows, e nao no JSON do projeto. Nao compartilhe suas chaves."));
        auto* columns=new QHBoxLayout;
        columns->setSpacing(12);
        v->addLayout(columns,1);
        auto* apis=new QGroupBox("Chaves, modelos e testes de API",page);
        auto* apiArea=new QVBoxLayout(apis);
        apiArea->setSpacing(6);
        apis->setStyleSheet("QPushButton {padding:5px 9px;}");
        columns->addWidget(apis,1);
        auto* form=new QFormLayout;
        form->setVerticalSpacing(5);
        googleKey=new QLineEdit;googleKey->setEchoMode(QLineEdit::Password);googleKey->setPlaceholderText("Cole a nova chave Google (vazio = manter existente)");
        form->addRow("API Google:",googleKey);
        openAiKey=new QLineEdit;openAiKey->setEchoMode(QLineEdit::Password);openAiKey->setPlaceholderText("Cole a nova chave OpenAI (vazio = manter existente)");
        form->addRow("API OpenAI:",openAiKey);
        geminiModel=new QComboBox;geminiModel->setEditable(true);geminiModel->addItems({"gemini-3.8-flash","gemini-3.7-flash","gemini-3.5-flash-lite"});
        geminiModel->setCurrentText(config.value("modeloGemini").toString());form->addRow("Gemini texto:",geminiModel);
        ttsModel=new QComboBox;ttsModel->setEditable(true);ttsModel->addItems({"gemini-3.8-flash-tts","gemini-3.8-flash-lite-tts"});
        ttsModel->setCurrentText(config.value("modeloGeminiTTS").toString());form->addRow("Gemini TTS:",ttsModel);
        openAiModel=new QComboBox;openAiModel->setEditable(true);openAiModel->addItems({"gpt-6-astra","gpt-6.1-sol","gpt-6-luna","gpt-5-mini"});
        openAiModel->setCurrentText(config.value("modeloOpenAI").toString());
        form->addRow("OpenAI texto:",openAiModel);
        normalizeCheck=new QCheckBox("Aplicar normalizacao de pico ao exportar WAV");normalizeCheck->setChecked(config.value("normalizarPico").toBool(true));
        form->addRow("Volume:",normalizeCheck);
        peakSpin=new QSpinBox;peakSpin->setRange(-6,-1);peakSpin->setSuffix(" dBFS");peakSpin->setValue(config.value("picoDb").toInt(-1));
        form->addRow("Pico maximo:",peakSpin);apiArea->addLayout(form);
        apiArea->addWidget(hint("Modelo OpenAI padrao: GPT-6 Astra (se estiver liberado na sua chave). Se a API negar acesso, escolha Sol ou Luna. A lista e editavel. Pico maximo nao equivale a LUFS."));
        auto* btns=new QHBoxLayout;auto* save=new QPushButton("Salvar APIs / audio");auto* delGoogle=new QPushButton("Apagar Google");
        auto* delOpen=new QPushButton("Apagar OpenAI");btns->addWidget(save);btns->addWidget(delGoogle);btns->addWidget(delOpen);apiArea->addLayout(btns);
        auto* state=hint("Credenciais armazenadas (isso nao confirma o acesso ao servidor).");
        apiArea->addWidget(state);
        auto* testButtons=new QHBoxLayout;
        auto* testGeminiText=new QPushButton("Google texto");
        auto* testGeminiTts=new QPushButton("Google voz");
        auto* testOpenAiText=new QPushButton("OpenAI texto");
        testButtons->addWidget(testGeminiText);
        testButtons->addWidget(testGeminiTts);
        testButtons->addWidget(testOpenAiText);
        apiArea->addLayout(testButtons);
        auto* resultLabel=hint("Os testes consultam os servidores e podem consumir cota. A chave nunca aparece no diagnostico.");
        resultLabel->setWordWrap(true);apiArea->addWidget(resultLabel);
        auto* diagnostics=new QPlainTextEdit;
        diagnostics->setReadOnly(true);
        diagnostics->setMaximumHeight(130);
        diagnostics->setPlaceholderText("Escolha um dos testes para ver a resposta HTTP, sem revelar a API key.");
        apiArea->addWidget(diagnostics);
        apiArea->addStretch();
        // Cadastro institucional separado das vozes sinteticas: uso por prompt.
        QVBoxLayout* identityLayout;auto* identityPage=makePage(identityLayout);
        identityPage->setObjectName("identidade");
        identityLayout->addWidget(heading("Dados da emissora e equipe real"));
        auto* stationBox=new QGroupBox("Informações para as locuções",identityPage);
        auto* stationLayout=new QVBoxLayout(stationBox);
        identityLayout->addWidget(stationBox,1);
        auto* subtabs=new QTabWidget(stationBox);
        stationLayout->addWidget(subtabs,1);
        auto* radioPage=new QWidget(subtabs);
        auto* radioLayout=new QVBoxLayout(radioPage);
        radioLayout->setSpacing(6);
        auto* radioForm=new QFormLayout;
        radioForm->setVerticalSpacing(5);
        const QJsonObject radio=config.value("dadosRadio").toObject();
        auto* radioName=new QLineEdit(radio.value("nome").toString("Catarina FM"));
        auto* radioFreq=new QLineEdit(radio.value("frequencia").toString("87.9"));
        auto* radioSlogan=new QLineEdit(radio.value("slogan").toString("A radio da nossa terra"));
        auto* radioWhats=new QLineEdit(radio.value("whatsapp").toString());
        auto* radioPhone=new QLineEdit(radio.value("telefone").toString());
        auto* radioAddress=new QLineEdit(radio.value("endereco").toString());
        auto* radioSite=new QLineEdit(radio.value("site").toString("catarinafm.com.br"));
        auto* radioInstagram=new QLineEdit(radio.value("instagram").toString("@RadioCatarinaFM"));
        auto* radioSocial=new QLineEdit(radio.value("redes").toString());
        radioForm->addRow("Radio:",radioName);radioForm->addRow("Frequencia:",radioFreq);
        radioForm->addRow("Slogan:",radioSlogan);radioForm->addRow("WhatsApp:",radioWhats);
        radioForm->addRow("Telefone:",radioPhone);radioForm->addRow("Endereco:",radioAddress);
        radioForm->addRow("Site:",radioSite);radioForm->addRow("Instagram:",radioInstagram);
        radioForm->addRow("Outras redes:",radioSocial);
        radioLayout->addLayout(radioForm);
        radioLayout->addWidget(hint("Disponivel nos prompts: {WHATSAPP_RADIO}, {SITE_RADIO}, {CHAMADA_RADIO} e outras variaveis pelo botao 'Variaveis do prompt'."));
        auto* saveStation=new QPushButton("SALVAR DADOS DA RADIO");
        radioLayout->addWidget(saveStation);
        radioLayout->addStretch();
        subtabs->addTab(radioPage,"Dados da Radio");

        auto* peoplePage=new QWidget(subtabs);
        auto* peopleLayout=new QVBoxLayout(peoplePage);
        peopleLayout->setSpacing(5);
        peopleLayout->addWidget(hint("Apresentadores reais e suas funcoes. Nao confundir com o cadastro de vozes Google."));
        auto* peopleList=new QListWidget(peoplePage);
        peopleList->setMaximumHeight(130);
        peopleLayout->addWidget(peopleList);
        auto* personName=new QLineEdit(peoplePage);
        auto* personRole=new QLineEdit(peoplePage);
        auto* personPrograms=new QLineEdit(peoplePage);
        auto* personProfile=new QPlainTextEdit(peoplePage);
        personProfile->setMaximumHeight(90);
        personProfile->setPlaceholderText("Como atua na radio, estilo, cuidados na locucao, quadros e outras informacoes...");
        auto* peopleForm=new QFormLayout;
        peopleForm->addRow("Nome:",personName);
        peopleForm->addRow("Funcao:",personRole);
        peopleForm->addRow("Programas:",personPrograms);
        peopleForm->addRow("Perfil:",personProfile);
        peopleLayout->addLayout(peopleForm);
        auto* peopleButtons=new QHBoxLayout;
        auto* newPerson=new QPushButton("+ PESSOA",peoplePage);
        auto* savePerson=new QPushButton("SALVAR",peoplePage);
        auto* deletePerson=new QPushButton("EXCLUIR",peoplePage);
        peopleButtons->addWidget(newPerson);peopleButtons->addWidget(savePerson);peopleButtons->addWidget(deletePerson);
        peopleLayout->addLayout(peopleButtons);
        peopleLayout->addStretch();
        subtabs->addTab(peoplePage,"Equipe real");
        auto selectedPerson=std::make_shared<QString>();
        auto refreshPeople=[this,peopleList,selectedPerson](){
            QSignalBlocker hold(peopleList);
            peopleList->clear();
            for(const auto& entry:config.value("equipeRadio").toArray()){
                const auto o=entry.toObject();
                auto* it=new QListWidgetItem(o.value("nome").toString()+"  -  "+o.value("funcao").toString());
                it->setData(Qt::UserRole,o.value("id").toString());peopleList->addItem(it);
            }
            selectListId(peopleList,*selectedPerson);
        };
        connect(peopleList,&QListWidget::currentItemChanged,this,[this,selectedPerson,personName,personRole,personPrograms,personProfile](QListWidgetItem* item,QListWidgetItem*){
            if(!item)return;
            *selectedPerson=item->data(Qt::UserRole).toString();
            for(const auto& entry:config.value("equipeRadio").toArray()){
                const auto o=entry.toObject();
                if(o.value("id").toString()!=*selectedPerson)continue;
                personName->setText(o.value("nome").toString());
                personRole->setText(o.value("funcao").toString());
                personPrograms->setText(o.value("programas").toString());
                personProfile->setPlainText(o.value("perfil").toString());break;
            }
        });
        connect(newPerson,&QPushButton::clicked,this,[selectedPerson,peopleList,personName,personRole,personPrograms,personProfile]{
            selectedPerson->clear();peopleList->clearSelection();peopleList->setCurrentRow(-1);
            personName->clear();personRole->clear();personPrograms->clear();personProfile->clear();personName->setFocus();
        });
        connect(savePerson,&QPushButton::clicked,this,[this,selectedPerson,personName,personRole,personPrograms,personProfile,refreshPeople]{
            if(personName->text().trimmed().isEmpty()){
                QMessageBox::information(this,"Equipe","Informe o nome do profissional.");return;
            }
            if(selectedPerson->isEmpty())*selectedPerson=newId();
            const QJsonObject person{{"id",*selectedPerson},{"nome",personName->text().trimmed()},
                {"funcao",personRole->text().trimmed()},{"programas",personPrograms->text().trimmed()},
                {"perfil",personProfile->toPlainText().trimmed()}};
            QJsonArray staff=config.value("equipeRadio").toArray();
            const int idx=findIndex(staff,*selectedPerson);
            if(idx>=0)staff.replace(idx,person);else staff.append(person);
            config["equipeRadio"]=staff;writeData();refreshPeople();refreshAll();
            statusBar()->showMessage("Profissional salvo. Vincule-o ao programa na aba Programas.",5000);
        });
        connect(deletePerson,&QPushButton::clicked,this,[this,selectedPerson,refreshPeople,personName,personRole,personPrograms,personProfile]{
            QJsonArray staff=config.value("equipeRadio").toArray();
            const int idx=findIndex(staff,*selectedPerson);if(idx<0)return;
            if(QMessageBox::question(this,"Excluir profissional","Excluir este perfil da equipe real?")!=QMessageBox::Yes)return;
            staff.removeAt(idx);config["equipeRadio"]=staff;selectedPerson->clear();writeData();refreshPeople();refreshAll();
            personName->clear();personRole->clear();personPrograms->clear();personProfile->clear();
        });
        connect(saveStation,&QPushButton::clicked,this,[this,radioName,radioFreq,radioSlogan,radioWhats,radioPhone,radioAddress,radioSite,radioInstagram,radioSocial]{
            config["dadosRadio"]=QJsonObject{{"nome",radioName->text().trimmed()},
                {"frequencia",radioFreq->text().trimmed()},{"slogan",radioSlogan->text().trimmed()},
                {"whatsapp",radioWhats->text().trimmed()},{"telefone",radioPhone->text().trimmed()},
                {"endereco",radioAddress->text().trimmed()},{"site",radioSite->text().trimmed()},
                {"instagram",radioInstagram->text().trimmed()},{"redes",radioSocial->text().trimmed()}};
            writeData();statusBar()->showMessage("Dados da radio salvos para os prompts.",5000);
        });
        refreshPeople();
        if(peopleList->count()>0)peopleList->setCurrentRow(0);

        auto refreshStatus=[state](){state->setText(QString("Google: %1 | OpenAI: %2 (armazenadas; acesso ainda nao comprovado)")
            .arg(credential(kGoogleCred).isEmpty()?"nao cadastrada":"cadastrada",
                 credential(kOpenAICred).isEmpty()?"nao cadastrada":"cadastrada"));};
        // Cada teste e uma requisicao pequena ao MESMO endpoint usado na producao.
        // Jamais imprimir body de autenticacao, segredo, Authorization ou API key.
        auto runApiTest=[this, diagnostics, resultLabel](QPushButton* button,int provider){
            const bool google=(provider!=2);
            const bool audio=(provider==1);
            if(google ? !googleKey->text().isEmpty() : !openAiKey->text().isEmpty()) {
                diagnostics->appendPlainText("Existe uma chave digitada mas ainda nao salva. Clique em Salvar configuracoes antes de testar.");
                return;
            }
            const QString service=provider==0?"Google texto":(audio?"Google TTS":"OpenAI texto");
            const QString model=provider==0?geminiModel->currentText().trimmed():
                (audio?ttsModel->currentText().trimmed():openAiModel->currentText().trimmed());
            const QByteArray key=credential(google?kGoogleCred:kOpenAICred);
            if(key.isEmpty()) {
                diagnostics->appendPlainText(service+": SEM CREDENCIAL lida do Windows. Salve as configuracoes antes de testar.");
                return;
            }
            if(model.isEmpty()){
                diagnostics->appendPlainText(service+": modelo vazio; selecione um modelo e teste novamente.");
                return;
            }
            const QUrl url(google?"https://generativelanguage.googleapis.com/v1beta/interactions":
                                   "https://api.openai.com/v1/responses");
            QJsonObject body{{"model",model}};
            if(audio) {
                body["input"]=QJsonArray{QJsonObject{{"type","user_input"},
                    {"content",QJsonArray{Interpretacao::parteComEstilo("Teste.", "")}}}};
                body["response_format"]=QJsonObject{{"type","audio"},{"mime_type","audio/wav"}};
                body["generation_config"]=QJsonObject{{"speech_config",QJsonArray{QJsonObject{{"voice","Kore"}}}}};
            } else {
                body["input"]="Responda apenas OK.";
            }
            QNetworkRequest request=authenticatedJsonRequest(url,key,google,audio?180000:120000);
            const QByteArray headerName=google?"x-goog-api-key":"Authorization";
            const bool headerPrepared=request.hasRawHeader(headerName) &&
                !request.rawHeader(headerName).isEmpty() &&
                (google || request.rawHeader(headerName).startsWith("Bearer "));
            diagnostics->appendPlainText("--- "+service+" | Modelo: "+model+" ---");
            diagnostics->appendPlainText("POST "+url.host()+url.path()+" | Credencial Windows: encontrada | Cabecalho local: "+
                                         (headerPrepared?"preparado":"AUSENTE")+" (valor oculto)");
            diagnostics->appendPlainText("Enviando... (sem reenvio automatico)");
            button->setEnabled(false);
            resultLabel->setText("Consultando "+service+". Nao feche esta janela durante o teste.");
            QNetworkReply* reply=network.post(request,QJsonDocument(body).toJson(QJsonDocument::Compact));
            connect(reply,&QNetworkReply::finished,this,[reply,button,diagnostics,resultLabel,service,model,google,audio,headerPrepared]{
                button->setEnabled(true);
                const int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                const QByteArray response=reply->readAll();
                const QJsonObject root=QJsonDocument::fromJson(response).object();
                const bool failed=reply->error()!=QNetworkReply::NoError || http<200 || http>=300;
                QString message;
                if(failed){
                    message=responseError(response,http,google);
                    if(reply->error()!=QNetworkReply::NoError && http==0)
                        message+=" | Rede: "+redactedErrorMessage(reply->errorString());
                    if(http==401 && !google && headerPrepared)
                        message+=" | Authorization foi preparado no Catarina; o servidor nao o reconheceu. Verifique proxy/redirecionamento da rede ou caminho da requisicao.";
                } else if(audio){
                    bool hasAudio=!root.value("output_audio").toObject().value("data").toString().isEmpty();
                    for(const QJsonValue& step:root.value("steps").toArray()) {
                        if(step.toObject().value("type").toString()!="model_output")continue;
                        for(const QJsonValue& content:step.toObject().value("content").toArray())
                            if(content.toObject().value("type").toString()=="audio" &&
                               !content.toObject().value("data").toString().isEmpty())hasAudio=true;
                    }
                    message=hasAudio?"SUCESSO: servico devolveu audio (descartado, nao salvo).":
                        "HTTP OK, mas a resposta nao trouxe audio valido no formato esperado.";
                } else {
                    QString out=root.value("output_text").toString();
                    if(google && out.isEmpty())out=findTextRecursively(root.value("steps"));
                    if(!google && out.isEmpty())out=findTextRecursively(root.value("output"));
                    message=out.isEmpty()?"HTTP OK; resposta recebida sem texto reconhecido.":
                        "SUCESSO: servidor gerou texto no modelo selecionado.";
                }
                const QString finalLine=service+" | HTTP "+QString::number(http)+" | "+message;
                diagnostics->appendPlainText(finalLine.left(850));
                resultLabel->setText(finalLine.left(500));
                reply->deleteLater();
            });
        };
        connect(testGeminiText,&QPushButton::clicked,this,[runApiTest,testGeminiText]{runApiTest(testGeminiText,0);});
        connect(testGeminiTts,&QPushButton::clicked,this,[runApiTest,testGeminiTts]{runApiTest(testGeminiTts,1);});
        connect(testOpenAiText,&QPushButton::clicked,this,[runApiTest,testOpenAiText]{runApiTest(testOpenAiText,2);});
        connect(save,&QPushButton::clicked,this,[this,refreshStatus]{
            bool ok=true;
            if(!googleKey->text().isEmpty())ok=saveCredential(kGoogleCred,googleKey->text().toUtf8()) && ok;
            if(!openAiKey->text().isEmpty())ok=saveCredential(kOpenAICred,openAiKey->text().toUtf8()) && ok;
            config["modeloGemini"]=geminiModel->currentText().trimmed();config["modeloGeminiTTS"]=ttsModel->currentText().trimmed();
            config["modeloOpenAI"]=openAiModel->currentText().trimmed();config["normalizarPico"]=normalizeCheck->isChecked();
            config["picoDb"]=peakSpin->value();writeData();
            // Nao apagar um segredo digitado se o Windows recusou o armazenamento.
            // Assim o operador pode tentar salvar novamente sem precisar redigita-lo.
            if(ok) { googleKey->clear(); openAiKey->clear(); }
            refreshStatus();
            QMessageBox::information(this,ok?"Configuracoes salvas":"Chave nao salva",
                ok?"Credenciais armazenadas e recuperadas no Windows. Execute os testes de API para confirmar o acesso remoto.":
                   "Nao foi possivel confirmar a gravacao/leitura da chave no Windows. O campo foi preservado para tentar salvar novamente.");
        });
        connect(delGoogle,&QPushButton::clicked,this,[this,refreshStatus]{if(QMessageBox::question(this,"Apagar Google","Excluir a chave Google armazenada no Windows?")==QMessageBox::Yes){deleteCredential(kGoogleCred);googleKey->clear();refreshStatus();}});
        connect(delOpen,&QPushButton::clicked,this,[this,refreshStatus]{if(QMessageBox::question(this,"Apagar OpenAI","Excluir a chave OpenAI armazenada no Windows?")==QMessageBox::Yes){deleteCredential(kOpenAICred);openAiKey->clear();refreshStatus();}});
        refreshStatus();tabs->addTab(page,"APIs e modelos");tabs->addTab(identityPage,"Emissora e equipe");
    }
    static void selectListId(QListWidget* list,const QString& id) {
        for(int i=0;i<list->count();++i)if(list->item(i)->data(Qt::UserRole).toString()==id){list->setCurrentRow(i);break;}
    }
    void refreshAll() {
        auto fill=[this](QListWidget* list,const QJsonArray& data,bool showCategory){
            const QString previous=list->currentItem()?list->currentItem()->data(Qt::UserRole).toString():QString{};
            QSignalBlocker block(list);list->clear();
            for(const QJsonValue& value:data){const QJsonObject o=value.toObject();
                const QString name=o.value("nome").toString();
                auto* item=new QListWidgetItem(showCategory?name+"   ·   "+o.value("categoria").toString():name);
                item->setData(Qt::UserRole,o.value("id").toString());list->addItem(item);
            }
            selectListId(list,previous);
        };
        fill(voiceList,voices,false);fill(programList,programs,false);fill(commandList,commands,true);fill(libraryList,commands,true);
        const auto comboFill=[this](QComboBox* combo,const QJsonArray& a,const QString& none){
            const QString previous=combo->currentData().toString();QSignalBlocker block(combo);combo->clear();combo->addItem(none,"");
            for(const QJsonValue& value:a){const auto o=value.toObject();combo->addItem(o.value("nome").toString(),o.value("id").toString());}
            setComboId(combo,previous);
        };
        if(programPresenter){
            const QString selected=programPresenter->currentData().toString();
            QSignalBlocker hold(programPresenter);
            programPresenter->clear();programPresenter->addItem("A definir / usar instrucoes do programa","");
            for(const auto& entry:config.value("equipeRadio").toArray()){
                const auto person=entry.toObject();
                programPresenter->addItem(person.value("nome").toString(),person.value("id").toString());
            }
            setComboId(programPresenter,selected);
        }
        comboFill(commandVoice,voices,"Padrao / definir na producao");comboFill(commandProgram,programs,"Nenhum programa vinculado");
        comboFill(prodVoice,voices,"Selecione um locutor cadastrado");comboFill(prodCommand,commands,"Sem prompt / texto livre");
        if(hourPanel)comboFill(hourPanel->locutor,voices,"Selecione um locutor cadastrado");
        refreshSavedTexts();
    }
    QString expanded(QString text) {
        text.replace("{HORA_CERTA}",QTime::currentTime().toString("HH:mm"));
        const QLocale locale(QLocale::Portuguese,QLocale::Brazil);
        text.replace("{DATA_ATUAL}",locale.toString(QDate::currentDate(),"dddd, d 'de' MMMM 'de' yyyy"));
        const auto cmd=getItem(commands,prodCommand?prodCommand->currentData().toString():QString());
        const auto program=getItem(programs,cmd.value("programaId").toString());
        return CatarinaWeatherPrompt::expand(catarinaStationExpand(text,config,program),CatarinaWeatherPrompt::snapshot());
    }
    QString createTextPrompt() {
        const QJsonObject cmd=getItem(commands,prodCommand->currentData().toString());
        const QJsonObject program=getItem(programs,cmd.value("programaId").toString());
        QString prompt="Crie uma locucao natural de radio em portugues brasileiro. Entregue somente o texto falado.\n";
        if(!program.isEmpty()) prompt+="Programa: "+program.value("nome").toString()+
            ".\nOrientacoes gerais: "+expanded(program.value("prompt").toString())+
            "\nTexto de exemplo: "+expanded(program.value("exemplo").toString())+"\n";
        if(!cmd.isEmpty()) prompt+="Categoria: "+cmd.value("categoria").toString()+".\nComando: "+cmd.value("nome").toString()+".\nInstrucoes: "+expanded(cmd.value("prompt").toString())+"\nExemplo: "+cmd.value("exemplo").toString()+"\n";
        const QString typed=productionText->toPlainText().trimmed();
        const QString instructions=productionInstructions->toPlainText().trimmed();
        if(!instructions.isEmpty())prompt+="Instrucoes adicionais do operador: "+expanded(instructions)+"\n";
        if(!typed.isEmpty())prompt+="Texto base para adaptar, se for o caso: "+typed+"\n";
        prompt+="Nao invente dados atuais, noticias, jogos, temperaturas ou musicas. Se faltarem dados para cumprir a tarefa, responda exatamente: DADOS ATUALIZADOS NECESSARIOS.";
        return prompt;
    }
    void setBusy(bool busy, const QString& message) {
        generateTextButton->setEnabled(!busy);generateVoiceButton->setEnabled(!busy);productionStatus->setText(message);
    }
    void createText() {
        if(isHourCommand(getItem(commands,prodCommand->currentData().toString()))){
            const QTime t=QTime::currentTime();
            const QString frase=QString::fromUtf8(HoraCerta::frase(t.hour(),t.minute(),++hourVariation).c_str());
            productionText->setPlainText(frase);
            productionStatus->setText("Hora certa criada localmente, sem usar API. Revise e gere voz Google.");
            setGenerationStep("Texto pronto sem IA.",100);
            return;
        }
        if(prodCommand->currentIndex()==0 && productionInstructions->toPlainText().trimmed().isEmpty()
           && productionText->toPlainText().trimmed().isEmpty()){
            QMessageBox::information(this,"Faltam instrucoes","Escolha um prompt ou escreva instrucoes no campo acima do texto final.");
            productionInstructions->setFocus();return;
        }
        const bool google=prodProvider->currentText()=="Gemini";
        const QByteArray key=credential(google?kGoogleCred:kOpenAICred);
        if(key.isEmpty()){QMessageBox::warning(this,"API nao cadastrada","Cadastre a chave correspondente na aba APIs e modelos.");tabs->setCurrentIndex(6);return;}
        const QString prompt=createTextPrompt();QUrl url(google?
           "https://generativelanguage.googleapis.com/v1beta/interactions":"https://api.openai.com/v1/responses");
        QJsonObject body;
        if(google){body={{"model",geminiModel->currentText().trimmed()},{"input",prompt}};}
        else{body={{"model",openAiModel->currentText().trimmed()},{"input",prompt}};}
        QNetworkRequest request=authenticatedJsonRequest(url,key,google);
        setBusy(true,"Gerando texto. Aguarde a resposta da API...");
        QNetworkReply* reply=network.post(request,QJsonDocument(body).toJson(QJsonDocument::Compact));
        trackReply(reply,"texto");
        connect(reply,&QNetworkReply::finished,this,[this,reply,google]{
            const QByteArray bytes=reply->readAll();const int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if(reply->error()!=QNetworkReply::NoError || http>=300){
                const QString message=reply->error()==QNetworkReply::OperationCanceledError?
                    "Geracao de texto cancelada.":"Falha ao gerar texto: "+responseError(bytes,http,google);
                setBusy(false,message);endGeneration(message,false);
                if(reply->error()!=QNetworkReply::OperationCanceledError)
                    QMessageBox::warning(this,"Erro na API de texto",message+"\n\nConfira a chave, o modelo e o acesso da sua API.");
                reply->deleteLater();return;
            }
            const QJsonObject root=QJsonDocument::fromJson(bytes).object();QString result=root.value("output_text").toString();
            if(result.isEmpty() && google)result=findTextRecursively(root.value("outputs"));
            if(result.isEmpty() && google) {
                for(const QJsonValue& step : root.value("steps").toArray()) {
                    const QJsonObject obj = step.toObject();
                    if(obj.value("type").toString() != "model_output") continue;
                    for(const QJsonValue& part : obj.value("content").toArray()) {
                        const QJsonObject piece = part.toObject();
                        if(piece.value("type").toString() == "text") result += piece.value("text").toString();
                    }
                }
            }
            if(result.isEmpty() && !google){const QJsonArray outs=root.value("output").toArray();for(auto entry:outs){
                for(auto part:entry.toObject().value("content").toArray())if(part.toObject().value("type").toString()=="output_text")result+=part.toObject().value("text").toString();}}
            if(result.trimmed().isEmpty()){
                const QString message="API respondeu, mas nenhum texto foi encontrado. Verifique modelo e resposta.";
                setBusy(false,message);endGeneration(message,false);
                QMessageBox::warning(this,"Sem texto na resposta",message+"\nVerifique as configuracoes e tente outro modelo.");
            }
            else {
                productionText->setPlainText(result.trimmed());
                setBusy(false,"Texto gerado. Revise e salve com o nome desejado.");
                endGeneration("Texto gerado com sucesso.",true);
            }
            reply->deleteLater();
        });
    }
    QString interpretacaoProduzir(const QJsonObject& voice) const {
        const QJsonObject cmd=getItem(commands,prodCommand->currentData().toString());
        const QJsonObject program=getItem(programs,cmd.value("programaId").toString());
        QString style=prodActingStyle->currentData().toString();
        if(style.isEmpty())style=cmd.value("estiloTTS").toString();
        if(style.isEmpty())style=program.value("estiloTTS").toString();
        if(style.isEmpty())style=voice.value("estiloTTS").toString("natural");
        QStringList inst;
        for(const QString& piece:{program.value("instrucaoVoz").toString(),
                                    cmd.value("instrucaoVoz").toString(),
                                    prodVoiceInstruction->toPlainText()})
            if(!piece.trimmed().isEmpty())inst << piece.trimmed();
        const bool hour=isHourCommand(cmd);
        return Interpretacao::compor(voice,style,prodActingIntensity->value(),
                                     prodAllowLaugh->isChecked(),inst.join("\n"),hour);
    }
    void createVoice(bool quickTest=false,const QString& testText={},const QString& testVoiceId={},
                     const QString& forcedStyle={},int forcedIntensity=-1,
                     bool forcedLaughs=false,const QString& forcedInstructions={},bool forHour=false) {
        const QString text=quickTest
            ? (testText.isEmpty()?QStringLiteral("Bom dia! Voce esta na Catarina FM, a radio da nossa terra. Uma otima programacao para voce!"):testText.trimmed())
            : productionText->toPlainText().trimmed();
        if(text.isEmpty()){QMessageBox::warning(this,"Texto vazio","Escreva ou gere primeiro o texto da locucao.");return;}
        if(!quickTest && productionTitle->text().trimmed().isEmpty()){
            QMessageBox::warning(this,"Nome obrigatorio","Informe o nome da locucao antes de gerar a voz.");productionTitle->setFocus();return;
        }
        const QJsonObject voice=getItem(voices,quickTest?(testVoiceId.isEmpty()?selectedVoice:testVoiceId):prodVoice->currentData().toString());
        if(voice.isEmpty()){QMessageBox::information(this,"Falta locutor","Cadastre e selecione um locutor Google.");tabs->setCurrentIndex(0);return;}
        const QByteArray key=credential(kGoogleCred);
        if(key.isEmpty()){QMessageBox::warning(this,"API Google ausente","Cadastre sua chave Google em APIs e modelos.");tabs->setCurrentIndex(6);return;}
        const int format=quickTest?0:productionFormat->currentIndex();
        if(format!=0 && ffmpegLocation().isEmpty()){
            QMessageBox::warning(this,"FFmpeg necessario","Para MP3, instale FFmpeg e reinicie a Central TTS, ou escolha WAV.");return;
        }
        QString path,mp3Path;
        bool temporaryWav=false;
        const int bitrate=productionBitrate->currentText().toInt();
        if(quickTest){
            path=QDir(QDir::tempPath()).filePath("catarina_tts_test_locutor_"+newId()+".wav");
        }else{
            const QString title=safeFilename(productionTitle->text());
            const QString defaultPath=QStandardPaths::writableLocation(QStandardPaths::MusicLocation)+"/"+title+(format==1?".mp3":".wav");
            QString chosen=QFileDialog::getSaveFileName(this,"Salvar audio TTS",defaultPath,"Audio (*.wav *.mp3)");
            if(chosen.isEmpty())return;
            const QString stem=chosenStem(chosen);
            temporaryWav=(format==1);
            path=temporaryWav?QDir(QDir::tempPath()).filePath("catarina_tts_voz_"+newId()+".wav"):stem+".wav";
            mp3Path=(format==0)?QString{}:stem+".mp3";
            if(format!=1 && QFileInfo::exists(path) &&
                 QMessageBox::question(this,"Arquivo existente","Substituir WAV existente?\n"+path)!=QMessageBox::Yes)return;
            if(!saveCurrentText())return;
        }
        const QString model=ttsModel->currentText().trimmed();
        QString instructions;
        if(!quickTest) instructions=interpretacaoProduzir(voice);
        else instructions=Interpretacao::compor(voice,forcedStyle,
            forcedIntensity>=0?forcedIntensity:60,forcedLaughs,forcedInstructions,forHour);
        const QJsonObject part=Interpretacao::parteComEstilo(text,instructions);
        QJsonObject body{{"model",model},
            {"input",QJsonArray{QJsonObject{{"type","user_input"},{"content",QJsonArray{part}}}}},
            {"response_format",QJsonObject{{"type","audio"},{"mime_type","audio/wav"}}},
            {"generation_config",QJsonObject{{"speech_config",QJsonArray{QJsonObject{{"voice",voice.value("vozGoogle").toString()}}}}}}};
        QNetworkRequest request=authenticatedJsonRequest(
            QUrl("https://generativelanguage.googleapis.com/v1beta/interactions"),key,true,180000);
        setBusy(true,"Gerando voz pelo Google Gemini TTS...");
        const bool doNorm=normalizeCheck->isChecked();const int peak=peakSpin->value();
        QNetworkReply* reply=network.post(request,QJsonDocument(body).toJson(QJsonDocument::Compact));
        trackReply(reply,"voz");
        connect(reply,&QNetworkReply::finished,this,[this,reply,path,mp3Path,temporaryWav,bitrate,doNorm,peak,quickTest]{
            const QByteArray bytes=reply->readAll();
            const int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if(reply->error()!=QNetworkReply::NoError || http>=300){
                const QString msg=reply->error()==QNetworkReply::OperationCanceledError?
                    "Geracao de voz cancelada.":"Falha ao gerar voz: "+responseError(bytes,http,true);
                setBusy(false,msg);endGeneration(msg,false);
                if(hourVoiceRunning && hourPanel){hourPanel->ocupado(false,msg);hourVoiceRunning=false;}
                if(reply->error()!=QNetworkReply::OperationCanceledError)
                    QMessageBox::warning(this,"Erro no Google TTS",msg+"\n\nConfira o modelo TTS, a chave e a voz selecionada.");
                reply->deleteLater();return;
            }
            setGenerationStep("Processando audio recebido...",0);
            const QJsonObject root=QJsonDocument::fromJson(bytes).object();
            const QJsonObject audio=root.value("output_audio").toObject();
            QString encoded=audio.value("data").toString();
            QString mime=audio.value("mime_type").toString();
            if(encoded.isEmpty()){
                for(const QJsonValue& step:root.value("steps").toArray()){
                    const QJsonObject item=step.toObject();if(item.value("type").toString()!="model_output")continue;
                    for(const QJsonValue& content:item.value("content").toArray()){
                        const QJsonObject audioItem=content.toObject();
                        if(audioItem.value("type").toString()=="audio"){
                            encoded=audioItem.value("data").toString();mime=audioItem.value("mime_type").toString();
                        }
                    }
                }
            }
            if(encoded.isEmpty()){
                for(const QJsonValue& val:root.value("outputs").toArray()){
                    const auto o=val.toObject();if(o.value("type").toString()=="audio")encoded=o.value("data").toString();
                }
            }
            if(encoded.isEmpty()){
                const QString msg="API respondeu sem audio reconhecivel. Verifique modelo TTS e configuracao da voz.";
                setBusy(false,msg);endGeneration(msg,false);
                if(hourVoiceRunning && hourPanel){hourPanel->ocupado(false,msg);hourVoiceRunning=false;}
                reply->deleteLater();return;
            }
            QByteArray wav=QByteArray::fromBase64(encoded.toUtf8());
            if(!wav.startsWith("RIFF")){
                if(mime.contains("l16",Qt::CaseInsensitive)||mime.contains("pcm",Qt::CaseInsensitive))wav=wrapPcm(wav);
                else{
                    const QString msg="Formato recebido nao e WAV/PCM. Arquivo nao foi salvo.";
                    setBusy(false,msg);endGeneration(msg,false);
                    if(hourVoiceRunning && hourPanel){hourPanel->ocupado(false,msg);hourVoiceRunning=false;}
                    reply->deleteLater();return;
                }
            }
            const bool normalized=doNorm && normalizeWavPeak(wav,peak);
            setGenerationStep("Salvando WAV...",65);
            QSaveFile file(path);
            if(!file.open(QIODevice::WriteOnly)||file.write(wav)!=wav.size()||!file.commit()){
                const QString msg="Nao foi possivel salvar WAV: "+path;
                setBusy(false,msg);endGeneration(msg,false);
                if(hourVoiceRunning && hourPanel){hourPanel->ocupado(false,msg);hourVoiceRunning=false;}
                reply->deleteLater();return;
            }
            if(quickTest){
                if(!lastVoiceTest.isEmpty()){mediaPlayer->stop();QFile::remove(lastVoiceTest);}
                lastVoiceTest=path;
                setBusy(false,"Teste de voz criado. Reproduzindo amostra do locutor.");
                endGeneration("Amostra de voz pronta.",true);
                if(hourVoiceRunning && hourPanel){
                    hourPanel->ocupado(false,"Audio gerado! Reproduzindo a frase da Hora Certa.");
                    hourPanel->progresso->setValue(100);hourVoiceRunning=false;
                }
                playFile(path);
                reply->deleteLater();return;
            }
            mixVoicePath->setText(path);
            const auto finishVoice=[this,path,mp3Path,temporaryWav,doNorm,normalized](bool ok,const QString& msg){
                if(ok){
                    const QString finalPath=mp3Path.isEmpty()?path:mp3Path;
                    if(temporaryWav){mixVoicePath->setText(finalPath);QFile::remove(path);}
                    const QString successMsg="Locucao pronta: "+finalPath+(doNorm?(normalized?" | Pico ajustado.":" | Pico nao ajustado."):"");
                    setBusy(false,successMsg);endGeneration(successMsg,true);
                    if(QMessageBox::question(this,"Audio TTS salvo","Audio salvo:\n"+finalPath+"\n\nAdicionar trilha na Mixagem?",QMessageBox::Yes|QMessageBox::No)==QMessageBox::Yes)
                        tabs->setCurrentIndex(4);
                }else{
                    setBusy(false,msg);endGeneration(msg,false);
                    QMessageBox::warning(this,"Falha ao exportar MP3",msg+"\nWAV preservado em: "+path);
                }
            };
            reply->deleteLater();
            if(mp3Path.isEmpty()){finishVoice(true,"WAV pronto.");return;}
            activeReply.clear();cancelGenerationButton->setEnabled(false);
            encodeMp3(path,mp3Path,bitrate,finishVoice,[this](int progress,const QString& stage){
                setGenerationStep(stage,progress);
            });
        });
    }

};

// Usa a pasta legada do TTS para manter os prompts, locutores e credenciais
// sem modificar os dados operacionais R21Z18E.  Nao salva chaves no JSON.
QString integratedTtsDataPath() {
#ifdef Q_OS_WIN
    QString local=qEnvironmentVariable("LOCALAPPDATA");
    if(!local.isEmpty()) {
        const QString folder=QDir(local).filePath("Catarina FM/CatarinaTTS");
        QDir().mkpath(folder);
        return QDir(folder).filePath("catarina_tts_dados_v5.json");
    }
#endif
    const QString folder=QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath("TTS");
    QDir().mkpath(folder);
    return QDir(folder).filePath("catarina_tts_dados_v5.json");
}

QWidget* showIntegratedTtsProduction(const QString& commandId,const QString& section) {
    static QPointer<CatarinaWindow> editor;
    if(!editor) {
        editor=new CatarinaWindow();
        editor->setAttribute(Qt::WA_DeleteOnClose,true);
    }
    editor->show();
    if(!commandId.isEmpty())editor->focusCommand(commandId);
    else if(!section.isEmpty())editor->focusSettings(section);
    editor->raise();
    editor->activateWindow();
    return editor;
}
