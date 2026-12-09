#define MyAppName "Catarina Automação FM"
#define MyAppVersion "1.0.16"
#define MyAppExeName "CatarinaFM_1_0_16.exe"
[Setup]
AppId={{1C1B8D6E-6417-4F39-9F38-73F4BF187C01}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher=Catarina FM
DefaultDirName=C:\Catarina Automação FM
UsePreviousAppDir=no
DefaultGroupName=Catarina Automação FM
DisableProgramGroupPage=yes
OutputDir=..\entrega-qt
OutputBaseFilename=Catarina_Automacao_FM_1_0_16_Setup_x64
SetupIconFile=..\qt116-source\CATARINA_AUTOMACAO_FM_1_0_16\assets\catarina_app.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2/normal
SolidCompression=yes
WizardStyle=modern
CloseApplications=no
RestartApplications=no
SetupLogging=yes
[Languages]
Name: "brazilianportuguese"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
[Tasks]
Name: "desktopicon"; Description: "Criar atalho na área de trabalho"; GroupDescription: "Atalhos:"
[Files]
Source: "..\qt116-dist\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
[Dirs]
Name: "{app}\COMPROVACAO"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\GRADES"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\MAPAS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\MÚSICAS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\COMERCIAIS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\HORA CERTA"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\CHAMADAS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\SPOTS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\LOCUÇÕES"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\NOTÍCIAS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\VINHETAS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\VINHETAS GERAIS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\VINHETAS CANTADAS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\VINHETAS PROGRAMAS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\PROGRAMAS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\TRILHAS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\TRILHAS GERAIS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\TRILHAS PROGRAMAS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\LEITURAS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\TTS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\RDS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\BACKUP"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\LOGS"; Permissions: users-modify; Flags: uninsneveruninstall
Name: "{app}\CACHE"; Permissions: users-modify; Flags: uninsneveruninstall
[Icons]
Name: "{group}\Catarina Automação FM"; Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"
Name: "{autodesktop}\Catarina Automação FM"; Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"; Tasks: desktopicon
[Code]
function InitializeSetup(): Boolean;
var
  Locator, WMI, Processes: Variant;
begin
  Result := False;
  if MsgBox('CANDIDATO NÃO HOMOLOGADO. Não instalar na estação em operação. Instale somente em ambiente de teste fora do AR. Feche a automação e os auxiliares antes de continuar. A instalação não apaga o Acervo, a GRADE ou o MAPA.', mbConfirmation, MB_OKCANCEL) <> IDOK then Exit;
  try
    Locator := CreateOleObject('WbemScripting.SWbemLocator');
    WMI := Locator.ConnectServer('localhost', 'root\CIMV2');
    Processes := WMI.ExecQuery('SELECT Name FROM Win32_Process WHERE Name LIKE ''CatarinaFM%'' OR Name = ''CatarinaAutomacaoFM.exe'' OR Name = ''CatarinaAudio.exe'' OR Name = ''CatarinaSupervisor.exe'' OR Name = ''CatarinaRestaurador.exe''');
    if Processes.Count > 0 then begin
      MsgBox('Há uma instância do Catarina ou um auxiliar em execução. Encerre normalmente antes de instalar. Nada foi alterado.', mbError, MB_OK);
      Exit;
    end;
  except
    MsgBox('Não foi possível conferir os processos. Feche a automação e confirme a instalação novamente após verificar o Gerenciador de Tarefas.', mbError, MB_OK);
    Exit;
  end;
  Result := True;
end;
