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
std::atomic<int> actualHz(0),actualBitrate(0);
std::atomic<ULONGLONG> diskFree(0),diskTotal(0),nextFile(0),meterTick(0);
std::atomic<bool> diskKnown(false);
void meterPeak(std::atomic<int>& target,int value){int prev=target.load(std::memory_order_relaxed);while(value>prev&&!target.compare_exchange_weak(prev,value,std::memory_order_relaxed)){}}
void diskInfo(const std::wstring& p){ULARGE_INTEGER a={},b={},c={};if(GetDiskFreeSpaceExW(p.c_str(),&a,&b,&c)){diskFree=a.QuadPart;diskTotal=b.QuadPart;diskKnown=true;}else diskKnown=false;}
int mp3Hz(int br){return br<=16?8000:br<=24?16000:br<=56?22050:br==144?24000:44100;}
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
  int output=mp3Hz(br);
  lame_set_in_samplerate(lame,hz);lame_set_out_samplerate(lame,output);lame_set_num_channels(lame,nch);lame_set_mode(lame,nch==1?MONO:JOINT_STEREO);lame_set_VBR(lame,vbr_off);lame_set_brate(lame,br);lame_set_quality(lame,3);lame_set_bWriteVbrTag(lame,0);
  if(lame_init_params(lame)<0)throw std::runtime_error("Unsupported MP3 parameters");
  bucket=now/(s.minutes*60);actualHz=lame_get_out_samplerate(lame);actualBitrate=lame_get_brate(lame);nextFile=(ULONGLONG)((bucket+1)*s.minutes*60);logmsg("MP3 opened");state=1;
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
 try{mkdirs(s.path);retentionCleanup(s);diskInfo(s.path);Com<IMMDeviceEnumerator> en;ck(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(en.out())));Com<IMMDevice> dev;
 if(s.id.empty())ck(en->GetDefaultAudioEndpoint(s.loopback?eRender:eCapture,eConsole,dev.out()));else ck(en->GetDevice(s.id.c_str(),dev.out()));
 Com<IAudioClient> ac;ck(dev->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,(void**)ac.out()));
 WAVEFORMATEX* raw=nullptr;ck(ac->GetMixFormat(&raw));std::unique_ptr<WAVEFORMATEX,decltype(&CoTaskMemFree)> fmt(raw,CoTaskMemFree);
 int hz=raw->nSamplesPerSec,bits=raw->wBitsPerSample,nc=raw->nChannels,stride=raw->nBlockAlign;bool fl=raw->wFormatTag==WAVE_FORMAT_IEEE_FLOAT;
 if(raw->wFormatTag==WAVE_FORMAT_EXTENSIBLE&&raw->cbSize>=22){auto x=(WAVEFORMATEXTENSIBLE*)raw;fl=x->SubFormat==KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;if(!fl&&x->SubFormat!=KSDATAFORMAT_SUBTYPE_PCM)throw std::runtime_error("Unsupported audio format");}
 else if(!fl&&raw->wFormatTag!=WAVE_FORMAT_PCM)throw std::runtime_error("Unsupported audio format");
 if(nc<1||hz<8000||hz>192000||(bits!=8&&bits!=16&&bits!=24&&bits!=32))throw std::runtime_error("Unsupported mix format");
 ck(ac->Initialize(AUDCLNT_SHAREMODE_SHARED,s.loopback?AUDCLNT_STREAMFLAGS_LOOPBACK:0,1000000,0,raw,nullptr));Com<IAudioCaptureClient> cap;ck(ac->GetService(IID_PPV_ARGS(cap.out())));ck(ac->Start());Encoder enc;ULONGLONG lastPacket=GetTickCount64(),lastClean=lastPacket,lastDisk=lastPacket;
 while(!quit){UINT32 count=0;ck(cap->GetNextPacketSize(&count));bool any=false;
 while(count&&!quit){BYTE* data=nullptr;UINT32 frames=0;DWORD flags=0;ck(cap->GetBuffer(&data,&frames,&flags,nullptr,nullptr));std::vector<short> l(frames),r(frames);int pl=0,pr=0;
 if(!(flags&AUDCLNT_BUFFERFLAGS_SILENT)&&data){for(UINT32 i=0;i<frames;++i){auto p=data+i*stride;int a=sample(p,bits,fl),b=nc>1?sample(p+bits/8,bits,fl):a;if(s.mono)a=b=(a+b)/2;l[i]=(short)a;r[i]=(short)b;pl=(std::max)(pl,abs(a));pr=(std::max)(pr,abs(b));}}
 ck(cap->ReleaseBuffer(frames));if(flags&AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY)logmsg("Audio discontinuity reported");meterPeak(peakL,pl);meterPeak(peakR,pr);meterTick=GetTickCount64();if((std::max)(pl,pr)>100)lastSound=GetTickCount64();if(frames)enc.write(s,hz,l,r);any=true;ck(cap->GetNextPacketSize(&count));}
 ULONGLONG now=GetTickCount64();if(any)lastPacket=now;else if(now-lastPacket>=250){size_t frames=(size_t)((now-lastPacket)*hz/1000);std::vector<short> zero(frames);enc.write(s,hz,zero,zero);lastPacket=now;}
 if(now-lastClean>3600000){retentionCleanup(s);lastClean=now;}if(now-lastDisk>=3000){diskInfo(s.path);lastDisk=now;}Sleep(5);
 }ac->Stop();enc.close();
 }catch(const std::exception& e){logmsg(e.what());state=2;nextFile=0;peakL=peakR=0;for(int i=0;i<20&&!quit;++i)Sleep(100);}
 }
 CoUninitialize();logmsg("Recording stopped");running=false;state=0;nextFile=0;peakL=peakR=0;
}
void devices(){add(source,L"Saida padrao - audio do PC");ids.push_back(L"");loop.push_back(true);add(source,L"Entrada padrao - linha / mesa");ids.push_back(L"");loop.push_back(false);
 Com<IMMDeviceEnumerator> en;if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(en.out()))))return;
 for(int flow=0;flow<2;++flow){Com<IMMDeviceCollection> col;if(FAILED(en->EnumAudioEndpoints(flow?eCapture:eRender,DEVICE_STATE_ACTIVE,col.out())))continue;UINT n=0;col->GetCount(&n);for(UINT i=0;i<n;++i){Com<IMMDevice> d;if(FAILED(col->Item(i,d.out())))continue;LPWSTR id=nullptr;if(FAILED(d->GetId(&id)))continue;std::wstring name=flow?L"Entrada: ":L"Saida: ";Com<IPropertyStore> st;if(SUCCEEDED(d->OpenPropertyStore(STGM_READ,st.out()))){PROPVARIANT v;PropVariantInit(&v);PROPERTYKEY key={{0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}},14};if(SUCCEEDED(st->GetValue(key,&v))&&v.vt==VT_LPWSTR)name+=v.pwszVal;PropVariantClear(&v);}add(source,name);ids.push_back(id);loop.push_back(!flow);CoTaskMemFree(id);}}
}
void persist(){int i=sel(source);if(i>=0){save(L"Device",ids[i]);save(L"Loop",loop[i]?L"1":L"0");}save(L"Rate",std::to_wstring(sel(rate)));save(L"Channels",std::to_wstring(sel(channels)));save(L"Split",std::to_wstring(sel(split)));save(L"Keep",std::to_wstring(sel(retention)));save(L"Folder",get(folder));save(L"AutoRecord",checked(recordStart)?L"1":L"0");save(L"AutoStart",checked(autoStart)?L"1":L"0");
 HKEY k;if(RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",0,nullptr,0,KEY_SET_VALUE,nullptr,&k,nullptr)==ERROR_SUCCESS){if(checked(autoStart)){wchar_t p[MAX_PATH];GetModuleFileNameW(nullptr,p,MAX_PATH);std::wstring cmd=L"\""+std::wstring(p)+L"\"";RegSetValueExW(k,L"CatarinaREC",0,REG_SZ,(BYTE*)cmd.c_str(),(DWORD)((cmd.size()+1)*sizeof(wchar_t)));}else RegDeleteValueW(k,L"CatarinaREC");RegCloseKey(k);}}
void controls(bool active){for(HWND h:{source,rate,channels,split,retention,folder,go})EnableWindow(h,!active);EnableWindow(stop,active);}
void begin(){if(running)return;if(worker.joinable())worker.join();int i=sel(source),r=sel(rate),c=sel(channels),sp=sel(split),ke=sel(retention);if(i<0||r<0||c<0||sp<0||ke<0||get(folder).empty())return;persist();Settings s{ids[i],get(folder),loop[i],rates[r],c==1,splits[sp],keeps[ke]};quit=false;running=true;state=2;actualHz=0;actualBitrate=0;nextFile=0;diskKnown=false;peakL=peakR=0;meterTick=0;started=GetTickCount64();controls(true);worker=std::thread(capture,s);}

const COLORREF BG=RGB(20,26,35), CARD=RGB(39,50,65), MUTED=RGB(177,187,200), WHITE=RGB(245,248,252), GREEN=RGB(35,199,99), RED=RGB(243,70,79), YELLOW=RGB(235,181,21), LINE=RGB(56,68,84), BLUE=RGB(96,165,250);
HFONT normalFont=nullptr,titleFont=nullptr,clockFont=nullptr,smallFont=nullptr,buttonFont=nullptr;
HBRUSH bgBrush=nullptr;
HWND adjustBtn=nullptr,backBtn=nullptr,openBtn=nullptr;
std::vector<HWND> settingsWidgets;
bool settingsPage=false,lastRunning=false;
double shownL=-60,shownR=-60,holdL=-60,holdR=-60;
ULONGLONG holdUntilL=0,holdUntilR=0,uiTick=0;
std::wstring elapsed(){ULONGLONG sec=running?(GetTickCount64()-started.load())/1000:0;wchar_t b[64];swprintf_s(b,64,L"%02llu:%02llu:%02llu",sec/3600,sec/60%60,sec%60);return b;}
std::wstring nextTime(){time_t t=(time_t)nextFile.load();if(!t)return L"--:--:--";tm lt={};localtime_s(&lt,&t);wchar_t b[40];wcsftime(b,40,L"%H:%M:%S",&lt);return b;}
std::wstring gb(ULONGLONG n){wchar_t b[40];swprintf_s(b,40,L"%.1f GB",(double)n/1000000000.0);return b;}
std::wstring comboText(HWND h){int i=sel(h);if(i<0)return L"";int n=(int)SendMessageW(h,CB_GETLBTEXTLEN,i,0);if(n<0)return L"";std::vector<wchar_t> b(n+1);SendMessageW(h,CB_GETLBTEXT,i,(LPARAM)b.data());return b.data();}
void rect(HDC dc,int x,int y,int w,int h,COLORREF c){RECT r={x,y,x+w,y+h};HBRUSH b=CreateSolidBrush(c);FillRect(dc,&r,b);DeleteObject(b);}
void rounded(HDC dc,int x,int y,int w,int h,int radius,COLORREF c){HBRUSH b=CreateSolidBrush(c);HGDIOBJ ob=SelectObject(dc,b),op=SelectObject(dc,GetStockObject(NULL_PEN));RoundRect(dc,x,y,x+w,y+h,radius,radius);SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(b);}
void txt(HDC dc,const std::wstring& text,int x,int y,int w,int h,HFONT f,COLORREF c,UINT align=DT_LEFT){RECT r={x,y,x+w,y+h};auto old=SelectObject(dc,f);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,c);DrawTextW(dc,text.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|align);SelectObject(dc,old);}
HFONT font(int px,int weight){return CreateFontW(-px,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");}
HWND ctl(const wchar_t* cls,const wchar_t* label,DWORD style,int x,int y,int w,int h,int id=0){HWND c=CreateWindowExW(0,cls,label,WS_CHILD|style,x,y,w,h,win,(HMENU)(INT_PTR)id,instance,nullptr);SendMessageW(c,WM_SETFONT,(WPARAM)normalFont,TRUE);return c;}
HWND setting(const wchar_t* cls,const wchar_t* label,DWORD style,int x,int y,int w,int h,int id=0){HWND c=ctl(cls,label,style,x,y,w,h,id);settingsWidgets.push_back(c);return c;}
void label(const wchar_t* s,int x,int y){setting(L"STATIC",s,0,x,y,180,24);}
int index(const wchar_t* key,int def,int count){int v=GetPrivateProfileIntW(L"REC",key,def,ini.c_str());return v>=0&&v<count?v:def;}
void showPage(bool page){settingsPage=page;for(HWND c:settingsWidgets)ShowWindow(c,page?SW_SHOW:SW_HIDE);for(HWND c:{go,stop,adjustBtn})ShowWindow(c,page?SW_HIDE:SW_SHOW);InvalidateRect(win,nullptr,FALSE);}
double db(int peak){return peak>0?(std::max)(-60.0,20.0*log10((double)peak/32768.0)):-60.0;}
void updateMeter(double& level,double& hold,ULONGLONG& until,int raw,double dt,ULONGLONG now){double t=db(raw);level=(std::max)(t,level-33.0*dt);if(t>=hold){hold=t;until=now+450;}else if(now>=until)hold=(std::max)(level,hold-50.0*dt);}
void drawMeter(HDC dc,int y,const wchar_t* name,double v,double hold){
 txt(dc,name,24,y,22,20,normalFont,MUTED);
 const int count=40,x=49,step=15,width=12;
 int lit=(int)ceil((v+60.0)/60.0*count),marker=(int)ceil((hold+60.0)/60.0*count)-1;
 lit=(std::max)(0,(std::min)(count,lit));
 for(int i=0;i<count;++i){double d=-60.0+60.0*(i+1)/count;COLORREF c=d>=-3?RED:d>=-12?YELLOW:GREEN;
 rect(dc,x+i*step,y,width,20,i<lit?c:RGB(47,57,70));if(i==marker&&hold>-59.5)rect(dc,x+i*step,y,width,3,WHITE);}
}
void dashboard(HDC dc){
 DrawIconEx(dc,24,24,LoadIconW(instance,MAKEINTRESOURCEW(1)),36,36,0,nullptr,DI_NORMAL);
 txt(dc,L"CATARINA REC",72,20,355,30,titleFont,WHITE);txt(dc,L"CENSURA DIGITAL  \u2022  1.0",72,50,365,22,smallFont,MUTED);
 int st=state.load();bool silent=st==1&&GetTickCount64()-lastSound.load()>30000;
 std::wstring statusText=st==1?(silent?L"SIL\u00caNCIO":L"GRAVANDO"):st==2?L"RECONECTANDO":st==3?L"ERRO":L"PARADO";
 COLORREF accent=st==1?(silent?YELLOW:GREEN):st==2?YELLOW:st==3?RED:MUTED;
 rounded(dc,477,29,177,32,28,st==1&&!silent?RGB(20,58,45):CARD);
 rounded(dc,488,41,8,8,8,accent);txt(dc,statusText,501,29,144,32,smallFont,accent,DT_CENTER);
 rect(dc,24,88,630,1,LINE);
 txt(dc,L"TEMPO DE GRAVA\u00c7\u00c3O",24,104,630,25,normalFont,MUTED,DT_CENTER);
 txt(dc,elapsed(),24,135,630,59,clockFont,WHITE,DT_CENTER);
 drawMeter(dc,209,L"L",shownL,holdL);drawMeter(dc,240,L"R",shownR,holdR);
 for(int i=0;i<=5;++i){int x=49+i*118;txt(dc,std::to_wstring(-60+i*12),x-8,264,40,20,smallFont,MUTED,i==5?DT_RIGHT:DT_LEFT);}
 int r=sel(rate);int br=actualBitrate.load();if(!running||!br)br=r>=0?rates[r]:320;int hz=actualHz.load();if(!running||!hz)hz=mp3Hz(br);
 std::wstring format=L"MP3  \u2022  "+std::to_wstring(br)+L" kbps  \u2022  "+std::to_wstring(hz)+L" Hz  \u2022  "+(sel(channels)==1?L"Mono":L"Est\u00e9reo");
 txt(dc,format,24,287,630,25,normalFont,MUTED,DT_CENTER);
 rect(dc,24,406,630,1,LINE);
 txt(dc,L"Pr\u00f3ximo arquivo",24,418,320,24,normalFont,MUTED);txt(dc,nextTime(),344,418,310,24,normalFont,WHITE,DT_RIGHT);
 txt(dc,L"Reten\u00e7\u00e3o autom\u00e1tica",24,448,320,24,normalFont,MUTED);txt(dc,comboText(retention),344,448,310,24,normalFont,WHITE,DT_RIGHT);
 txt(dc,L"Disco dispon\u00edvel",24,478,310,24,normalFont,MUTED);bool known=diskKnown.load();auto f=diskFree.load(),total=diskTotal.load();txt(dc,known?gb(f):L"Aguardando medi\u00e7\u00e3o",334,478,320,24,normalFont,known&&f<1024ULL*1024*1024?RED:GREEN,DT_RIGHT);
 rounded(dc,24,513,630,7,7,LINE);if(known&&total){int width=(int)(630.0*(std::min)(1.0,(double)f/(double)total));if(width>0)rounded(dc,24,513,width,7,7,f<1024ULL*1024*1024?RED:GREEN);}
}
void paint(HWND h){PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);HDC mem=CreateCompatibleDC(dc);HBITMAP bmp=CreateCompatibleBitmap(dc,r.right,r.bottom);
 if(mem&&bmp){auto old=SelectObject(mem,bmp);FillRect(mem,&r,bgBrush);if(settingsPage){txt(mem,L"AJUSTES",24,20,600,40,titleFont,WHITE);txt(mem,L"Configura\u00e7\u00f5es de captura e armazenamento",24,60,630,24,normalFont,MUTED);rect(mem,24,94,630,1,LINE);if(running)txt(mem,L"Pare a grava\u00e7\u00e3o para alterar a fonte ou qualidade.",24,435,630,28,normalFont,YELLOW);}else dashboard(mem);BitBlt(dc,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right-ps.rcPaint.left,ps.rcPaint.bottom-ps.rcPaint.top,mem,ps.rcPaint.left,ps.rcPaint.top,SRCCOPY);SelectObject(mem,old);}
 else {FillRect(dc,&r,bgBrush);if(!settingsPage)dashboard(dc);}
 if(bmp)DeleteObject(bmp);if(mem)DeleteDC(mem);EndPaint(h,&ps);
}
void paintButton(DRAWITEMSTRUCT* d){HDC dc=d->hDC;RECT r=d->rcItem;FillRect(dc,&r,bgBrush);bool disabled=(d->itemState&ODS_DISABLED)!=0,pressed=(d->itemState&ODS_SELECTED)!=0;COLORREF c=disabled?RGB(30,39,51):pressed?RGB(51,67,87):CARD;rounded(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,14,c);
 int w=r.right-r.left,h=r.bottom-r.top;COLORREF fg=disabled?RGB(103,115,130):WHITE;UINT id=d->CtlID;
 if(id==101||id==102||id==106){int x=r.left+w/2,y=r.top+20;if(id==101)rounded(dc,x-10,y-10,20,20,20,disabled?RGB(115,54,60):RED);else if(id==102){rounded(dc,x-9,y-9,18,18,4,fg);rounded(dc,x-6,y-6,12,12,3,c);}else txt(dc,L"\u2699",x-25,y-16,50,32,titleFont,fg,DT_CENTER);txt(dc,get(d->hwndItem),r.left,r.top+38,w,h-42,buttonFont,fg,DT_CENTER);}
 else txt(dc,get(d->hwndItem),r.left,r.top,w,h,buttonFont,fg,DT_CENTER);
 if(d->itemState&ODS_FOCUS){RECT focus=r;InflateRect(&focus,-5,-5);DrawFocusRect(dc,&focus);}
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){switch(msg){
 case WM_CREATE:{win=h;bgBrush=CreateSolidBrush(BG);normalFont=font(16,FW_NORMAL);titleFont=font(25,FW_SEMIBOLD);clockFont=font(49,FW_SEMIBOLD);smallFont=font(14,FW_NORMAL);buttonFont=font(15,FW_SEMIBOLD);
 label(L"Dispositivo",24,116);source=setting(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,210,112,444,260);devices();int i=0;auto id=read(L"Device",L"");bool lp=read(L"Loop",L"1")==L"1";for(size_t j=0;j<ids.size();++j)if(ids[j]==id&&loop[j]==lp){i=(int)j;break;}select(source,i);
 label(L"Qualidade MP3 CBR",24,162);rate=setting(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,210,158,210,260);for(int b:rates)add(rate,std::to_wstring(b)+L" kbps");select(rate,index(L"Rate",17,18));
 channels=setting(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,435,158,219,110);add(channels,L"Est\u00e9reo");add(channels,L"Mono");select(channels,index(L"Channels",0,2));
 label(L"Divis\u00e3o dos arquivos",24,208);split=setting(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,210,204,210,190);for(int b:splits)add(split,std::to_wstring(b)+L" min");select(split,index(L"Split",4,6));
 label(L"Reten\u00e7\u00e3o",24,254);retention=setting(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,210,250,210,210);for(int b:keeps)add(retention,b?std::to_wstring(b)+L" dias":L"Sem excluir");select(retention,index(L"Keep",0,8));
 label(L"Pasta de grava\u00e7\u00e3o",24,300);folder=setting(L"EDIT",read(L"Folder",(home+L"\\GRAVACOES").c_str()).c_str(),WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,210,296,444,28);
 autoStart=setting(L"BUTTON",L"Iniciar com Windows",BS_AUTOCHECKBOX|WS_TABSTOP,24,348,295,27,103);recordStart=setting(L"BUTTON",L"Gravar ao abrir",BS_AUTOCHECKBOX|WS_TABSTOP,340,348,310,27,104);SendMessageW(autoStart,BM_SETCHECK,read(L"AutoStart",L"0")==L"1",0);SendMessageW(recordStart,BM_SETCHECK,read(L"AutoRecord",L"0")==L"1",0);
 openBtn=setting(L"BUTTON",L"ABRIR PASTA",BS_OWNERDRAW|WS_TABSTOP,24,474,302,46,105);backBtn=setting(L"BUTTON",L"SALVAR E VOLTAR",BS_OWNERDRAW|WS_TABSTOP,342,474,312,46,107);
 go=ctl(L"BUTTON",L"GRAVAR",BS_OWNERDRAW|WS_TABSTOP,24,323,202,66,101);stop=ctl(L"BUTTON",L"PARAR",BS_OWNERDRAW|WS_TABSTOP,238,323,202,66,102);adjustBtn=ctl(L"BUTTON",L"AJUSTES",BS_OWNERDRAW|WS_TABSTOP,452,323,202,66,106);
 controls(false);showPage(false);SetTimer(h,1,25,nullptr);SetTimer(h,2,1000,nullptr);if(checked(recordStart))PostMessageW(h,WM_COMMAND,101,0);return 0;}
 case WM_COMMAND:switch(LOWORD(w)){case 101:begin();InvalidateRect(h,nullptr,FALSE);break;case 102:quit=true;EnableWindow(stop,FALSE);break;case 103:case 104:persist();break;case 105:try{mkdirs(get(folder));ShellExecuteW(h,L"open",get(folder).c_str(),nullptr,nullptr,SW_SHOW);}catch(...){MessageBoxW(h,L"N\u00e3o foi poss\u00edvel abrir a pasta.",L"Catarina REC",MB_OK);}break;case 106:showPage(true);break;case 107:if(!running)diskKnown=false;persist();showPage(false);break;}return 0;
 case WM_TIMER:{if(w==1){auto now=GetTickCount64();double dt=uiTick?(std::min)(0.25,(double)(now-uiTick)/1000.0):0.025;uiTick=now;int a=peakL.exchange(0),b=peakR.exchange(0);if(!running||state!=1){a=b=0;}updateMeter(shownL,holdL,holdUntilL,a,dt,now);updateMeter(shownR,holdR,holdUntilR,b,dt,now);if(!settingsPage){RECT r={24,207,654,262};InvalidateRect(h,&r,FALSE);}}
 else if(w==2){bool active=running.load();if(!active&&worker.joinable())worker.join();if(lastRunning!=active||!active){controls(active);lastRunning=active;}if(!active)EnableWindow(stop,FALSE);if(!settingsPage)InvalidateRect(h,nullptr,FALSE);}return 0;}
 case WM_DRAWITEM:paintButton((DRAWITEMSTRUCT*)l);return TRUE;
 case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:SetBkColor((HDC)w,BG);SetTextColor((HDC)w,WHITE);return (LRESULT)bgBrush;
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:paint(h);return 0;
 case WM_CLOSE:if(running&&MessageBoxW(h,L"Encerrar a grava\u00e7\u00e3o e sair?",L"Catarina REC",MB_YESNO|MB_ICONWARNING)!=IDYES)return 0;quit=true;if(worker.joinable())worker.join();persist();DestroyWindow(h);return 0;
 case WM_DESTROY:KillTimer(h,1);KillTimer(h,2);for(HFONT f:{normalFont,titleFont,clockFont,smallFont,buttonFont})if(f)DeleteObject(f);if(bgBrush)DeleteObject(bgBrush);PostQuitMessage(0);return 0;
 }return DefWindowProcW(h,msg,w,l);}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int show){instance=inst;HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\CatarinaREC_1");if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(mutex);return 0;}wchar_t p[MAX_PATH];if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,nullptr,SHGFP_TYPE_CURRENT,p)))return 1;home=std::wstring(p)+L"\\Catarina REC";try{mkdirs(home);}catch(...){return 1;}ini=home+L"\\settings.ini";
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);INITCOMMONCONTROLSEX cc={sizeof(cc),ICC_STANDARD_CLASSES|ICC_PROGRESS_CLASS};InitCommonControlsEx(&cc);WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));wc.lpszClassName=L"CatarinaREC";RegisterClassW(&wc);
 DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;RECT r={0,0,678,542};AdjustWindowRect(&r,style,FALSE);HWND h=CreateWindowW(wc.lpszClassName,L"CATARINA REC 1.0 - Censura Digital",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,nullptr);if(!h)return 1;ShowWindow(h,show);MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}CoUninitialize();CloseHandle(mutex);return 0;}
