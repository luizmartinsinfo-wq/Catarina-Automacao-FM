#include "useraccess.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFormLayout>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPasswordDigestor>
#include <QPair>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <algorithm>
#include <optional>

namespace CatarinaUsers {
namespace {
QList<Account> accounts;
Account session;
bool authenticated=false;
QString errorText;
QString uniqueSalt(){
    QByteArray salt(24,Qt::Uninitialized);
    for(int i=0;i<salt.size();i+=4){
        const quint32 v=QRandomGenerator::system()->generate();
        for(int j=0;j<4&&i+j<salt.size();++j)salt[i+j]=static_cast<char>((v>>(j*8))&255);
    }
    return QString::fromLatin1(salt.toHex());
}
QString passwordHash(const QString& password,const QString& salt){
    return QString::fromLatin1(QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha256,password.toUtf8(),QByteArray::fromHex(salt.toLatin1()),
        200000,32).toHex());
}
// Credenciais vazias representam explicitamente um perfil sem senha.
// Compatibilidade: cadastros anteriores com hash PBKDF2 continuam validos.
bool hasPassword(const Account& a){return !a.salt.isEmpty() && !a.hash.isEmpty();}
void setPassword(Account& a,const QString& password){
    if(password.isEmpty()){
        a.salt.clear();
        a.hash.clear();
        return;
    }
    a.salt=uniqueSalt();
    a.hash=passwordHash(password,a.salt);
}
bool matches(const QString& entered,const QString& stored){
    const QByteArray a=entered.toLatin1(),b=stored.toLatin1();
    if(a.size()!=b.size())return false;
    unsigned char diff=0;
    for(int i=0;i<a.size();++i)diff|=static_cast<unsigned char>(a[i]^b[i]);
    return diff==0;
}
bool load(){
    accounts.clear();errorText.clear();
    QFile input(storedAccountsPath());
    if(!input.exists())return true;
    if(!input.open(QIODevice::ReadOnly)){errorText="Não foi possível abrir o cadastro de usuários.";return false;}
    QJsonParseError parsed;
    const auto doc=QJsonDocument::fromJson(input.readAll(),&parsed);
    if(parsed.error!=QJsonParseError::NoError||!doc.isObject()||doc.object().value("schema").toInt()!=1){
        errorText="Cadastro de usuários inválido. Por segurança, acesso bloqueado.";return false;
    }
    for(const auto& value:doc.object().value("accounts").toArray()){
        const auto obj=value.toObject();
        Account a;
        a.name=obj.value("name").toString().trimmed();a.salt=obj.value("salt").toString();a.hash=obj.value("hash").toString();
        a.admin=obj.value("admin").toBool(false);
        a.canOperate=obj.value("operate").toBool(true);a.canStop=obj.value("stop").toBool(false);
        a.canPreview=obj.value("preview").toBool(true);a.canButtons=obj.value("buttons").toBool(true);
        a.canRead=obj.value("read").toBool(true);a.canTts=obj.value("tts").toBool(false);
        for(const auto& id:obj.value("hiddenModules").toArray())if(id.isString())a.hiddenModules<<id.toString();
        for(const auto& id:obj.value("folders").toArray())if(id.isString())a.allowedFolders<<id.toString();
        const bool noPassword=a.salt.isEmpty() && a.hash.isEmpty();
        const bool validPassword=a.salt.size()==48 && a.hash.size()==64;
        if(a.name.isEmpty() || (!noPassword && !validPassword)){
            errorText="Dados de autenticação inválidos.";return false;
        }
        for(const auto& other:accounts)if(other.name.compare(a.name,Qt::CaseInsensitive)==0){errorText="Usuários duplicados no cadastro.";return false;}
        accounts<<a;
    }
    if(accounts.isEmpty()||std::count_if(accounts.cbegin(),accounts.cend(),[](const Account& a){return a.admin;})!=1){
        errorText="É necessário um único Administrador no cadastro.";return false;
    }
    return true;
}
bool save(){
    const QString path=storedAccountsPath();
    if(!QDir().mkpath(QFileInfo(path).absolutePath()))return false;
    QJsonArray list;
    for(const auto& a:accounts){
        QJsonArray ids;for(const auto& folder:a.allowedFolders)ids.append(folder);
        QJsonArray hidden;for(const auto& key:a.hiddenModules)hidden.append(key);
        list.append(QJsonObject{{"name",a.name},{"salt",a.salt},{"hash",a.hash},
            {"admin",a.admin},{"operate",a.canOperate},{"stop",a.canStop},
            {"preview",a.canPreview},{"buttons",a.canButtons},{"read",a.canRead},{"tts",a.canTts},{"hiddenModules",hidden},{"folders",ids}});
    }
    QSaveFile file(path);const auto bytes=QJsonDocument(QJsonObject{{"schema",1},{"accounts",list}}).toJson(QJsonDocument::Indented);
    return file.open(QIODevice::WriteOnly)&&file.write(bytes)==bytes.size()&&file.commit();
}
// Uma senha preenchida deve ter no minimo 8 caracteres; vazio significa
// entrar SEM senha. A remocao exige confirmacao explicita.
bool askPassword(QWidget* parent,QString& password,bool twice){
    bool ok=false;
    password=QInputDialog::getText(parent,twice?"Definir senha (opcional)":"Senha",
        "Deixe em branco para entrar SEM senha.\nSe preferir senha, digite pelo menos 8 caracteres:",
        QLineEdit::Password,{},&ok);
    if(!ok)return false;
    if(password.isEmpty()){
        return QMessageBox::question(parent,"Confirmar acesso sem senha",
            "Deseja permitir acesso a este perfil SEM senha?\n\n"
            "Qualquer pessoa com acesso ao computador podera entrar neste perfil, "
            "inclusive no Administrador se este for o perfil selecionado.",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;
    }
    if(password.size()<8){
        QMessageBox::warning(parent,"Senha","Use pelo menos 8 caracteres ou deixe totalmente em branco para nao usar senha.");
        return false;
    }
    if(twice){
        const auto repeat=QInputDialog::getText(parent,"Confirmar senha","Repita a senha:",QLineEdit::Password,{},&ok);
        if(!ok||repeat!=password){QMessageBox::warning(parent,"Senha","As senhas não conferem.");return false;}
    }
    return true;
}
bool loginDialog(QWidget* parent){
    QDialog dialog(parent);dialog.setWindowTitle("Catarina FM • Identificar operador");
    QVBoxLayout layout(&dialog);
    layout.addWidget(new QLabel("A troca de usuário não reinicia nem interrompe o áudio NO AR.",&dialog));
    QComboBox users(&dialog);for(const auto& a:accounts)users.addItem(a.name);
    QLineEdit pass(&dialog);pass.setEchoMode(QLineEdit::Password);
    QLabel passwordLabel("Senha:",&dialog);
    QFormLayout fields;fields.addRow("Usuário:",&users);fields.addRow(&passwordLabel,&pass);layout.addLayout(&fields);
    QLabel info(&dialog);info.setStyleSheet("color:#85b5a7;");layout.addWidget(&info);
    auto refreshCredentialUi=[&](int index){
        const bool requiresPassword=index>=0 && index<accounts.size() && hasPassword(accounts.at(index));
        pass.clear();
        passwordLabel.setVisible(requiresPassword);
        pass.setVisible(requiresPassword);
        pass.setEnabled(requiresPassword);
        info.setText(requiresPassword ? "Este perfil utiliza senha." : "Este perfil não utiliza senha. Clique em Entrar.");
    };
    QObject::connect(&users,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,refreshCredentialUi);
    refreshCredentialUi(users.currentIndex());
    QLabel error(&dialog);error.setStyleSheet("color:#e38f83;");layout.addWidget(&error);
    QDialogButtonBox controls(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);
    if(auto* okButton=controls.button(QDialogButtonBox::Ok))okButton->setText("Entrar");
    layout.addWidget(&controls);
    QObject::connect(&controls,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(&controls,&QDialogButtonBox::accepted,&dialog,[&]{
        const int index=users.currentIndex();
        if(index<0||index>=accounts.size())return;
        const auto& a=accounts.at(index);
        if(!hasPassword(a)||matches(passwordHash(pass.text(),a.salt),a.hash)){
            session=a;authenticated=true;dialog.accept();return;
        }
        pass.clear();error.setText("Senha incorreta. Nenhuma permissão foi alterada.");pass.setFocus();
    });
    return dialog.exec()==QDialog::Accepted;
}
}
QString storedAccountsPath(){return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath("usuarios_operadores_v1.json");}
Account current(){return session;}
QString name(){return authenticated?session.name:QString();}
bool isAdmin(){return authenticated&&session.admin;}
bool mayOperate(){return authenticated&&(session.admin||session.canOperate);}
bool mayStop(){return authenticated&&(session.admin||session.canStop);}
bool mayPreview(){return authenticated&&(session.admin||session.canPreview);}
bool mayButtons(){return authenticated&&(session.admin||session.canButtons);}
bool mayRead(){return authenticated&&(session.admin||session.canRead);}
bool mayTts(){return authenticated&&(session.admin||session.canTts);}
bool moduleVisible(const QString& key){return !session.hiddenModules.contains(key);}
QStringList foldersAllowed(){return isAdmin()?QStringList():session.allowedFolders;}
static QString handoffProof(const Account& account,const QString& grant){
    return QString::fromLatin1(QCryptographicHash::hash(
        (grant+"|"+account.name+"|"+account.salt+"|"+account.hash).toUtf8(),
        QCryptographicHash::Sha256).toHex());
}
QString restartOperatorProof(const QString& grant){
    return authenticated&&!grant.isEmpty()?handoffProof(session,grant):QString{};
}
bool resumeOperator(const QString& name,const QString& grant,const QString& proof){
    authenticated=false;session=Account{};
    if(name.isEmpty()||grant.isEmpty()||proof.size()!=64||!load())return false;
    for(const auto& account:accounts)if(account.name==name&&handoffProof(account,grant)==proof){
        session=account;authenticated=true;return true;
    }
    return false;
}
bool initialLogin(QWidget* parent){
    if(!load()){QMessageBox::critical(parent,"Controle de usuários",errorText);return false;}
    if(accounts.isEmpty()){
        QMessageBox::information(parent,"Configuração inicial","Configure o Administrador. Você pode criar uma senha ou deixar o campo em branco para entrar sem senha. Não existe senha padrão.");
        QString pw;if(!askPassword(parent,pw,true))return false;
        Account admin;admin.name="Administrador";admin.admin=true;admin.canStop=true;
        setPassword(admin,pw);accounts<<admin;
        if(!save()){QMessageBox::critical(parent,"Cadastro","Não foi possível salvar o Administrador.");return false;}
    }
    return loginDialog(parent);
}
bool switchLogin(QWidget* parent){
    // Troca de usuário também BLOQUEIA a sessão anterior. Cancelar não devolve
    // acesso de administrador sem nova autenticação. O motor AR não é tocado.
    authenticated=false;session=Account{};
    if(!load()){QMessageBox::warning(parent,"Usuários",errorText);return false;}
    return loginDialog(parent);
}
void manage(QWidget* parent,const QList<QPair<QString,QString>>& registeredFolders){
    if(!isAdmin())return;
    if(!load()){QMessageBox::warning(parent,"Usuários",errorText);return;}
    QDialog dlg(parent);dlg.setWindowTitle("Catarina FM • Administração de usuários");dlg.resize(680,590);
    QVBoxLayout layout(&dlg);
    layout.addWidget(new QLabel("O Administrador controla operadores, permissões e pastas visíveis. A programação NO AR não é modificada.",&dlg));
    QListWidget users(&dlg);layout.addWidget(&users);
    auto fill=[&]{users.clear();for(const auto& a:accounts)users.addItem(a.name+(a.admin?" — ADMINISTRADOR":" — OPERADOR"));};fill();
    auto edit=[&](int index,bool newUser){
        Account a;if(!newUser){if(index<0||index>=accounts.size())return;a=accounts.at(index);}
        QDialog form(&dlg);form.setWindowTitle(newUser?"Novo operador":"Permissões e senha");form.resize(650,760);
        QVBoxLayout body(&form);QFormLayout fields;
        QLineEdit username(a.name,&form);username.setReadOnly(a.admin);fields.addRow("Nome:",&username);
        QCheckBox operate("Pode comandar PLAY / PAUSA / PRÓXIMO",&form);operate.setChecked(a.canOperate);operate.setEnabled(!a.admin);
        QCheckBox stop("Pode usar STOP AR",&form);stop.setChecked(a.canStop);stop.setEnabled(!a.admin);
        QCheckBox preview("Pode usar pré-escuta",&form);preview.setChecked(a.canPreview);preview.setEnabled(!a.admin);
        QCheckBox buttons("Pode usar Botoneira",&form);buttons.setChecked(a.canButtons);buttons.setEnabled(!a.admin);
        QCheckBox read("Pode acessar Leitura TXT",&form);read.setChecked(a.admin||a.canRead);read.setEnabled(!a.admin);
        QCheckBox tts("Pode acessar producao e atualizacao manual TTS",&form);tts.setChecked(a.admin||a.canTts);tts.setEnabled(!a.admin);
        body.addLayout(&fields);body.addWidget(&operate);body.addWidget(&stop);body.addWidget(&preview);body.addWidget(&buttons);body.addWidget(&read);body.addWidget(&tts);
        body.addWidget(new QLabel("Módulos visíveis neste perfil (ocultar não para o AR):",&form));
        QListWidget modules(&form);body.addWidget(&modules,2);
        const QList<QPair<QString,QString>> moduleList={{"vu","VU Broadcast"},{"current","Em execução"},{"next","Próximo áudio"},{"pauseEta","Próxima pausa"},{"blockEta","Próximo bloco"},{"punctuality","Pontualidade"},{"weather","Temperatura e previsão"},{"clock","Relógio e data"},{"wave","Forma de onda"},{"library","Biblioteca"},{"preview","Controles de pré-escuta"},{"buttons","Botoneira"},{"read","Leitura TXT"},{"tts","TTS"},{"ttsInfo","Detalhes TTS da GRADE"},{"pauseCommand","Comando PAUSA"},{"clockCommand","Comando HORA CERTA"}};
        for(const auto& module:moduleList){
            auto* item=new QListWidgetItem(module.second,&modules);item->setData(Qt::UserRole,module.first);
            item->setFlags(item->flags()|Qt::ItemIsUserCheckable);item->setCheckState(a.hiddenModules.contains(module.first)?Qt::Unchecked:Qt::Checked);
        }
        QPushButton allVisible("Mostrar todos os módulos",&form);body.addWidget(&allVisible);
        QObject::connect(&allVisible,&QPushButton::clicked,&form,[&]{for(int i=0;i<modules.count();++i)modules.item(i)->setCheckState(Qt::Checked);});
        body.addWidget(new QLabel("Pastas visíveis na Biblioteca (desmarcadas ficam ocultas):",&form));
        QListWidget folders(&form);body.addWidget(&folders,1);
        for(const auto& entry:registeredFolders){
            auto* item=new QListWidgetItem(entry.second,&folders);item->setData(Qt::UserRole,entry.first);
            item->setFlags(item->flags()|Qt::ItemIsUserCheckable);
            item->setCheckState((a.admin||a.allowedFolders.contains(entry.first))?Qt::Checked:Qt::Unchecked);
        }
        QLabel securityNote("Senha opcional: sem senha, qualquer pessoa pode acessar este perfil.\nO Administrador também pode usar sem senha.",&form);
        securityNote.setWordWrap(true);body.addWidget(&securityNote);
        QPushButton password(newUser?"Definir senha (opcional)":
            (hasPassword(a)?"Alterar / remover senha":"Adicionar senha (opcional)"),&form);
        body.addWidget(&password);
        std::optional<QString> pendingPassword;
        QObject::connect(&password,&QPushButton::clicked,&form,[&]{
            QString candidate;
            if(askPassword(&form,candidate,true)){
                pendingPassword=candidate;
                password.setText(candidate.isEmpty()?"Sem senha (confirmado)":"Nova senha definida");
            }
        });
        QDialogButtonBox buttonsBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&form);body.addWidget(&buttonsBox);
        QObject::connect(&buttonsBox,&QDialogButtonBox::rejected,&form,&QDialog::reject);
        QObject::connect(&buttonsBox,&QDialogButtonBox::accepted,&form,[&]{
            const auto name=username.text().trimmed();
            if(name.isEmpty()){QMessageBox::warning(&form,"Cadastro","Informe o nome do usuário.");return;}
            for(int k=0;k<accounts.size();++k)if((newUser||k!=index)&&accounts[k].name.compare(name,Qt::CaseInsensitive)==0){
                QMessageBox::warning(&form,"Cadastro","Já existe um usuário com esse nome.");return;
            }
            a.name=name;a.canOperate=operate.isChecked();a.canStop=stop.isChecked();a.canPreview=preview.isChecked();a.canButtons=buttons.isChecked();a.canRead=read.isChecked();a.canTts=tts.isChecked();
            a.hiddenModules.clear();for(int i=0;i<modules.count();++i)if(modules.item(i)->checkState()!=Qt::Checked)a.hiddenModules<<modules.item(i)->data(Qt::UserRole).toString();
            if(!a.admin){a.allowedFolders.clear();for(int i=0;i<folders.count();++i)if(folders.item(i)->checkState()==Qt::Checked)a.allowedFolders<<folders.item(i)->data(Qt::UserRole).toString();}
            if(pendingPassword.has_value())setPassword(a,*pendingPassword);
            // Para novo operador, o padrao e senha vazia (sem autenticação por senha).
            // Para usuario antigo, manter a senha anterior ate que o administrador
            // escolha explicitamente uma alteracao ou remocao.
            auto old=accounts;
            if(newUser)accounts<<a;else accounts[index]=a;
            if(!save()){accounts=old;QMessageBox::critical(&form,"Cadastro","Erro ao salvar. Cadastro anterior preservado.");return;}
            form.accept();
        });
        if(form.exec()==QDialog::Accepted){fill();if(a.admin&&session.admin)session=a;}
    };
    QHBoxLayout actions;QPushButton add("ADICIONAR OPERADOR",&dlg),change("EDITAR SELECIONADO",&dlg),remove("REMOVER OPERADOR",&dlg);
    actions.addWidget(&add);actions.addWidget(&change);actions.addWidget(&remove);layout.addLayout(&actions);
    QObject::connect(&add,&QPushButton::clicked,&dlg,[&]{edit(-1,true);});
    QObject::connect(&change,&QPushButton::clicked,&dlg,[&]{edit(users.currentRow(),false);});
    QObject::connect(&remove,&QPushButton::clicked,&dlg,[&]{
        int i=users.currentRow();if(i<0||i>=accounts.size()||accounts[i].admin)return;
        if(QMessageBox::question(&dlg,"Remover operador","Remover "+accounts[i].name+"? Não altera a programação.")!=QMessageBox::Yes)return;
        const auto old=accounts;accounts.removeAt(i);
        if(!save()){accounts=old;QMessageBox::warning(&dlg,"Cadastro","Não foi possível remover.");return;}fill();
    });
    QDialogButtonBox close(QDialogButtonBox::Close,&dlg);layout.addWidget(&close);
    QObject::connect(&close,&QDialogButtonBox::rejected,&dlg,&QDialog::accept);
    dlg.exec();
}
}
