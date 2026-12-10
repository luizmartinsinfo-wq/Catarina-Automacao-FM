#ifndef WINVER
#define WINVER 0x0601
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <ks.h>
#include <ksmedia.h>
#include <lame/lame.h>
#include <atomic>
#include <thread>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <stdexcept>
#include <memory>
#include <cstring>

template<class T> struct Com { T* p=nullptr; ~Com(){if(p)p->Release();} T** out(){return &p;} T* operator->(){return p;} };
void ck(HRESULT hr){if(FAILED(hr))throw std::runtime_error("WASAPI error "+std::to_string((unsigned long)hr));}
std::wstring home,ini; HWND win,source,rate,channels,split,folder,retention,autoStart,recordStart,go,stop,status,vuL,vuR; HINSTANCE instance;
std::atomic<bool> running(false),quit(false); std::atomic<int> peakL(0),peakR(0),state(0); std::atomic<ULONGLONG> lastSound(0),started(0); std::thread worker;
std::vector<std::wstring> ids; std::vector<bool> loop; const int rates[]={8,16,24,32,40,48,56,64,80,96,112,128,144,160,192,224,256,320};
const int splits[]={5,10,15,30,60,120}; const int keeps[]={0,7,15,30,60,90,180,365};
std::wstring get(HWND h){int n=GetWindowTextLengthW(h); std::vector<wchar_t> b(n+1); GetWindowTextW(h,b.data(),n+1);return b.data();}
std::wstring read(const wchar_t* key,const wchar_t* def){wchar_t b[32768];GetPrivateProfileStringW(L"REC",key,def,b,32768,ini.c_str());return b;}
void save(const wchar_t* key,const std::wstring& v){WritePrivateProfileStringW(L"REC",key,v.c_str(),ini.c_str());}
int sel(HWND h){return (int)SendMessageW(h,CB_GETCURSEL,0,0);}
void select(HWND h,int i){SendMessageW(h,CB_SETCURSEL,i,0);}
void add(HWND h,const std::wstring& s){SendMessageW(h,CB_ADDSTRING,0,(LPARAM)s.c_str());}
bool checked(HWND h){return SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED;}
void mkdirs(const std::wstring& p){int e=SHCreateDirectoryExW(nullptr,p.c_str(),nullptr);if(e!=ERROR_SUCCESS&&e!=ERROR_ALREADY_EXISTS&&e!=ERROR_FILE_EXISTS)throw std::runtime_error("Cannot create recording folder");}
void logmsg(const char* m){FILE* f=_wfopen((home+L"\\CATARINA_REC.log").c_str(),L"ab");if(f){time_t t=time(nullptr);tm a={};localtime_s(&a,&t);fprintf(f,"%04d-%02d-%02d %02d:%02d:%02d %s\n",a.tm_year+1900,a.tm_mon+1,a.tm_mday,a.tm_hour,a.tm_min,a.tm_sec,m);fclose(f);}}
struct Settings{std::wstring id,path;bool loopback;int bitrate,mono,minutes,days;};
struct Encoder{
 lame_t lame=nullptr; FILE* file=nullptr; int hz=0,br=0,nch=0; std::wstring pathname; time_t bucket=-1;
 ~Encoder(){close();}
 void close(){if(lame){unsigned char buf[8192];int n=lame_encode_flush(lame,buf,sizeof(buf));if(file&&n>0&&fwrite(buf,1,n,file)!=(size_t)n)logmsg("Final write failed");lame_close(lame);lame=nullptr;}if(file){if(fclose(file))logmsg("File close failed");file=nullptr;}}
 void open(const Settings& s,int inputRate,time_t now){
  close(); tm lt={};localtime_s(&lt,&now);wchar_t day[32],name[64];wcsftime(day,32,L"%Y-%m-%d",&lt);wcsftime(name,64,L"%Hh%Mm%Ss",&lt);
  std::wstring dir=s.path+L"\\"+day; mkdirs(dir);
  ULARGE_INTEGER free={};if(!GetDiskFreeSpaceExW(dir.c_str(),&free,nullptr,nullptr)||free.QuadPart<64ULL*1024*1024)throw std::runtime_error("Disk low or unavailable");
  for(int i=0;i<1000&&!file;++i){pathname=dir+L"\\REC_"+name+(i?L"_"+std::to_wstring(i):L"")+L".mp3";if(GetFileAttributesW(pathname.c_str())==INVALID_FILE_ATTRIBUTES)file=_wfopen(pathname.c_str(),L"wb");}
  if(!file)throw std::runtime_error("Cannot open MP3");
  lame=lame_init();if(!lame)throw std::runtime_error("LAME init failed");
  hz=inputRate;br=s.bitrate;nch=s.mono?1:2;
  int output=br<=16?8000:br<=24?16000:br<=56?22050:br==144?24000:44100;
  lame_set_in_samplerate(lame,hz);lame_set_out_samplerate(lame,output);lame_set_num_channels(lame,nch);lame_set_mode(lame,nch==1?MONO:JOINT_STEREO);lame_set_VBR(lame,vbr_off);lame_set_brate(lame,br);lame_set_quality(lame,3);lame_set_bWriteVbrTag(lame,0);
  if(lame_init_params(lame)<0)throw std::runtime_error("Unsupported MP3 parameters");
  bucket=now/(s.minutes*60);logmsg("MP3 opened");
 }
 void write(const Settings& s,int inputRate,const std::vector<short>& l,const std::vector<short>& r){
  time_t now=time(nullptr);if(!file||hz!=inputRate||now/(s.minutes*60)!=bucket)open(s,inputRate,now);
  std::vector<unsigned char> b((size_t)(1.25*l.size())+7200);
  int n=lame_encode_buffer(lame,l.data(),r.data(),(int)l.size(),b.data(),(int)b.size());
  if(n<0||fwrite(b.data(),1,n,file)!=(size_t)n||fflush(file))throw std::runtime_error("MP3 write failed");
 }
};
int sample(const BYTE* p,int bits,bool fl){if(fl&&bits==32){float f;memcpy(&f,p,4);return std::isfinite(f)?(int)((std::max)(-1.f,(std::min)(1.f,f))*32767):0;}if(bits==16){short v;memcpy(&v,p,2);return v;}if(bits==24){int v=p[0]|(p[1]<<8)|(p[2]<<16);if(v&0x800000)v|=0xff000000;return v>>8;}if(bits==32){int v;memcpy(&v,p,4);return v>>16;}if(bits==8)return ((int)*p-128)<<8;return 0;}
void retentionCleanup(const Settings& s){
 if(s.days<=0)return;WIN32_FIND_DATAW d={};HANDLE h=FindFirstFileW((s.path+L"\\*").c_str(),&d);if(h==INVALID_HANDLE_VALUE)return;
 do{std::wstring n=d.cFileName;if(!(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(d.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)||n.size()!=10||n[4]!=L'-'||n[7]!=L'-')continue;
 int y=0,m=0,day=0;if(swscanf_s(n.c_str(),L"%d-%d-%d",&y,&m,&day)!=3||y<2000||m<1||m>12||day<1||day>31)continue;
 tm t={};t.tm_year=y-1900;t.tm_mon=m-1;t.tm_mday=day;t.tm_isdst=-1;time_t date=mktime(&t);if(date==-1||time(nullptr)-date<(s.days+1)*86400LL)continue;
 std::wstring dir=s.path+L"\\"+n;WIN32_FIND_DATAW f={};HANDLE g=FindFirstFileW((dir+L"\\REC_*.mp3").c_str(),&f);if(g!=INVALID_HANDLE_VALUE){do{if(!(f.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))DeleteFileW((dir+L"\\"+f.cFileName).c_str());}while(FindNextFileW(g,&f));FindClose(g);}RemoveDirectoryW(dir.c_str());
 }while(FindNextFileW(h,&d));FindClose(h);
}
void capture(Settings s){
 HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);if(FAILED(init)){state=3;running=false;return;}started=GetTickCount64();lastSound=started.load();logmsg("Recording requested");
 while(!quit){
 try{mkdirs(s.path);retentionCleanup(s);Com<IMMDeviceEnumerator> en;ck(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(en.out())));Com<IMMDevice> dev;
 if(s.id.empty())ck(en->GetDefaultAudioEndpoint(s.loopback?eRender:eCapture,eConsole,dev.out()));else ck(en->GetDevice(s.id.c_str(),dev.out()));
 Com<IAudioClient> ac;ck(dev->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,(void**)ac.out()));
 WAVEFORMATEX* raw=nullptr;ck(ac->GetMixFormat(&raw));std::unique_ptr<WAVEFORMATEX,decltype(&CoTaskMemFree)> fmt(raw,CoTaskMemFree);
 int hz=raw->nSamplesPerSec,bits=raw->wBitsPerSample,nc=raw->nChannels,stride=raw->nBlockAlign;bool fl=raw->wFormatTag==WAVE_FORMAT_IEEE_FLOAT;
 if(raw->wFormatTag==WAVE_FORMAT_EXTENSIBLE&&raw->cbSize>=22){auto x=(WAVEFORMATEXTENSIBLE*)raw;fl=x->SubFormat==KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;if(!fl&&x->SubFormat!=KSDATAFORMAT_SUBTYPE_PCM)throw std::runtime_error("Unsupported audio format");}
 else if(!fl&&raw->wFormatTag!=WAVE_FORMAT_PCM)throw std::runtime_error("Unsupported audio format");
 if(nc<1||hz<8000||hz>192000||(bits!=8&&bits!=16&&bits!=24&&bits!=32))throw std::runtime_error("Unsupported mix format");
 ck(ac->Initialize(AUDCLNT_SHAREMODE_SHARED,s.loopback?AUDCLNT_STREAMFLAGS_LOOPBACK:0,1000000,0,raw,nullptr));Com<IAudioCaptureClient> cap;ck(ac->GetService(IID_PPV_ARGS(cap.out())));ck(ac->Start());Encoder enc;state=1;ULONGLONG lastPacket=GetTickCount64(),lastClean=lastPacket;
 while(!quit){UINT32 count=0;ck(cap->GetNextPacketSize(&count));bool any=false;
 while(count&&!quit){BYTE* data=nullptr;UINT32 frames=0;DWORD flags=0;ck(cap->GetBuffer(&data,&frames,&flags,nullptr,nullptr));std::vector<short> l(frames),r(frames);int pl=0,pr=0;
 if(!(flags&AUDCLNT_BUFFERFLAGS_SILENT)&&data){for(UINT32 i=0;i<frames;++i){auto p=data+i*stride;int a=sample(p,bits,fl),b=nc>1?sample(p+bits/8,bits,fl):a;if(s.mono)a=b=(a+b)/2;l[i]=(short)a;r[i]=(short)b;pl=(std::max)(pl,abs(a));pr=(std::max)(pr,abs(b));}}
 ck(cap->ReleaseBuffer(frames));if(flags&AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY)logmsg("Audio discontinuity reported");peakL=pl*100/32768;peakR=pr*100/32768;if((std::max)(pl,pr)>100)lastSound=GetTickCount64();if(frames)enc.write(s,hz,l,r);any=true;ck(cap->GetNextPacketSize(&count));}
 ULONGLONG now=GetTickCount64();if(any)lastPacket=now;else if(now-lastPacket>=250){size_t frames=(size_t)((now-lastPacket)*hz/1000);std::vector<short> zero(frames);enc.write(s,hz,zero,zero);lastPacket=now;peakL=peakR=0;}
 if(now-lastClean>3600000){retentionCleanup(s);lastClean=now;}Sleep(10);
 }ac->Stop();enc.close();
 }catch(const std::exception& e){logmsg(e.what());state=2;peakL=peakR=0;for(int i=0;i<20&&!quit;++i)Sleep(100);}
 }
 CoUninitialize();logmsg("Recording stopped");running=false;state=0;
}
void devices(){add(source,L"Saida padrao - audio do PC");ids.push_back(L"");loop.push_back(true);add(source,L"Entrada padrao - linha / mesa");ids.push_back(L"");loop.push_back(false);
 Com<IMMDeviceEnumerator> en;if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(en.out()))))return;
 for(int flow=0;flow<2;++flow){Com<IMMDeviceCollection> col;if(FAILED(en->EnumAudioEndpoints(flow?eCapture:eRender,DEVICE_STATE_ACTIVE,col.out())))continue;UINT n=0;col->GetCount(&n);for(UINT i=0;i<n;++i){Com<IMMDevice> d;if(FAILED(col->Item(i,d.out())))continue;LPWSTR id=nullptr;if(FAILED(d->GetId(&id)))continue;std::wstring name=flow?L"Entrada: ":L"Saida: ";Com<IPropertyStore> st;if(SUCCEEDED(d->OpenPropertyStore(STGM_READ,st.out()))){PROPVARIANT v;PropVariantInit(&v);PROPERTYKEY key={{0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}},14};if(SUCCEEDED(st->GetValue(key,&v))&&v.vt==VT_LPWSTR)name+=v.pwszVal;PropVariantClear(&v);}add(source,name);ids.push_back(id);loop.push_back(!flow);CoTaskMemFree(id);}}
}
void persist(){int i=sel(source);if(i>=0){save(L"Device",ids[i]);save(L"Loop",loop[i]?L"1":L"0");}save(L"Rate",std::to_wstring(sel(rate)));save(L"Channels",std::to_wstring(sel(channels)));save(L"Split",std::to_wstring(sel(split)));save(L"Keep",std::to_wstring(sel(retention)));save(L"Folder",get(folder));save(L"AutoRecord",checked(recordStart)?L"1":L"0");save(L"AutoStart",checked(autoStart)?L"1":L"0");
 HKEY k;if(RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",0,nullptr,0,KEY_SET_VALUE,nullptr,&k,nullptr)==ERROR_SUCCESS){if(checked(autoStart)){wchar_t p[MAX_PATH];GetModuleFileNameW(nullptr,p,MAX_PATH);std::wstring cmd=L"\""+std::wstring(p)+L"\"";RegSetValueExW(k,L"CatarinaREC",0,REG_SZ,(BYTE*)cmd.c_str(),(DWORD)((cmd.size()+1)*sizeof(wchar_t)));}else RegDeleteValueW(k,L"CatarinaREC");RegCloseKey(k);}}
void controls(bool active){for(HWND h:{source,rate,channels,split,retention,folder,go})EnableWindow(h,!active);EnableWindow(stop,active);}
void begin(){if(running)return;if(worker.joinable())worker.join();int i=sel(source),r=sel(rate),c=sel(channels),sp=sel(split),ke=sel(retention);if(i<0||r<0||c<0||sp<0||ke<0||get(folder).empty())return;persist();Settings s{ids[i],get(folder),loop[i],rates[r],c==1,splits[sp],keeps[ke]};quit=false;running=true;state=2;controls(true);worker=std::thread(capture,s);}
HWND ctl(const wchar_t* cls,const wchar_t* label,DWORD style,int x,int y,int w,int h,int id=0){HWND c=CreateWindowExW(0,cls,label,WS_CHILD|WS_VISIBLE|style,x,y,w,h,win,(HMENU)(INT_PTR)id,instance,nullptr);SendMessageW(c,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);return c;}
void label(const wchar_t* s,int x,int y){ctl(L"STATIC",s,0,x,y,155,20);}
int index(const wchar_t* key,int def,int count){int v=GetPrivateProfileIntW(L"REC",key,def,ini.c_str());return v>=0&&v<count?v:def;}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){switch(msg){
 case WM_CREATE:{win=h;label(L"CATARINA REC | Censura digital",20,12);label(L"Dispositivo",20,44);source=ctl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,170,40,345,250);devices();int i=0;auto id=read(L"Device",L"");bool lp=read(L"Loop",L"1")==L"1";for(size_t j=0;j<ids.size();++j)if(ids[j]==id&&loop[j]==lp){i=(int)j;break;}select(source,i);
 label(L"Qualidade MP3 CBR",20,80);rate=ctl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,170,76,145,250);for(int b:rates)add(rate,std::to_wstring(b)+L" kbps");select(rate,index(L"Rate",17,18));
 channels=ctl(L"COMBOBOX",L"",CBS_DROPDOWNLIST,325,76,190,100);add(channels,L"Estereo");add(channels,L"Mono");select(channels,index(L"Channels",0,2));
 label(L"Divisao dos arquivos",20,116);split=ctl(L"COMBOBOX",L"",CBS_DROPDOWNLIST,170,112,145,170);for(int b:splits)add(split,std::to_wstring(b)+L" min");select(split,index(L"Split",4,6));
 label(L"Retencao",20,152);retention=ctl(L"COMBOBOX",L"",CBS_DROPDOWNLIST,170,148,145,200);for(int b:keeps)add(retention,b?std::to_wstring(b)+L" dias":L"Sem excluir");select(retention,index(L"Keep",0,8));
 label(L"Pasta de gravacao",20,188);folder=ctl(L"EDIT",read(L"Folder",(home+L"\\GRAVACOES").c_str()).c_str(),WS_BORDER|ES_AUTOHSCROLL,170,184,345,24);
 autoStart=ctl(L"BUTTON",L"Iniciar com Windows",BS_AUTOCHECKBOX,20,222,230,24,103);recordStart=ctl(L"BUTTON",L"Gravar ao abrir",BS_AUTOCHECKBOX,270,222,230,24,104);SendMessageW(autoStart,BM_SETCHECK,read(L"AutoStart",L"0")==L"1",0);SendMessageW(recordStart,BM_SETCHECK,read(L"AutoRecord",L"0")==L"1",0);
 label(L"L",20,261);vuL=ctl(PROGRESS_CLASSW,L"",PBS_SMOOTH,50,260,465,14);label(L"R",20,282);vuR=ctl(PROGRESS_CLASSW,L"",PBS_SMOOTH,50,281,465,14);
 status=ctl(L"STATIC",L"PARADO",0,20,310,495,35);go=ctl(L"BUTTON",L"GRAVAR",BS_PUSHBUTTON,20,350,145,34,101);stop=ctl(L"BUTTON",L"PARAR",BS_PUSHBUTTON,180,350,145,34,102);ctl(L"BUTTON",L"ABRIR PASTA",BS_PUSHBUTTON,340,350,175,34,105);controls(false);SetTimer(h,1,250,nullptr);if(checked(recordStart))PostMessageW(h,WM_COMMAND,101,0);return 0;}
 case WM_COMMAND:switch(LOWORD(w)){case 101:begin();break;case 102:quit=true;break;case 103:case 104:persist();break;case 105:try{mkdirs(get(folder));ShellExecuteW(h,L"open",get(folder).c_str(),nullptr,nullptr,SW_SHOW);}catch(...){MessageBoxW(h,L"Nao foi possivel abrir a pasta.",L"Catarina REC",MB_OK);}break;}return 0;
 case WM_TIMER:{SendMessageW(vuL,PBM_SETPOS,peakL.load(),0);SendMessageW(vuR,PBM_SETPOS,peakR.load(),0);int st=state;std::wstring text=st==1?L"GRAVANDO":st==2?L"FALHA / RECONECTANDO - consulte o log":st==3?L"ERRO DE INICIALIZACAO":L"PARADO";if(st==1){ULONGLONG sec=(GetTickCount64()-started.load())/1000;wchar_t b[64];swprintf_s(b,64,L" | %02llu:%02llu:%02llu",sec/3600,sec/60%60,sec%60);text+=b;if(GetTickCount64()-lastSound.load()>30000)text+=L" | ALERTA: SILENCIO";}SetWindowTextW(status,text.c_str());if(!running){controls(false);if(worker.joinable())worker.join();}return 0;}
 case WM_CLOSE:if(running&&MessageBoxW(h,L"Encerrar a gravacao e sair?",L"Catarina REC",MB_YESNO|MB_ICONWARNING)!=IDYES)return 0;quit=true;if(worker.joinable())worker.join();persist();DestroyWindow(h);return 0;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }return DefWindowProcW(h,msg,w,l);}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int show){instance=inst;HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\CatarinaREC_1");if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(mutex);return 0;}wchar_t p[MAX_PATH];if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,nullptr,SHGFP_TYPE_CURRENT,p)))return 1;home=std::wstring(p)+L"\\Catarina REC";try{mkdirs(home);}catch(...){return 1;}ini=home+L"\\settings.ini";
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);INITCOMMONCONTROLSEX cc={sizeof(cc),ICC_PROGRESS_CLASS};InitCommonControlsEx(&cc);WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);wc.lpszClassName=L"CatarinaREC";RegisterClassW(&wc);
 HWND h=CreateWindowW(wc.lpszClassName,L"CATARINA REC 1.0 - Censura Digital",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,552,440,nullptr,nullptr,inst,nullptr);if(!h)return 1;ShowWindow(h,show);MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}CoUninitialize();CloseHandle(mutex);return 0;}
