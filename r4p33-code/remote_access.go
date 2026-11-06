package main

// R4P38 etapa 1: painel completo em modo de observação na rede local.
// A porta remota NUNCA compartilha os endpoints de controle da janela oficial.
// O retorno ao ar continua exclusivamente sob a sessão local e seu lease.
import (
 "errors"
 "fmt"
 "io/fs"
 "log"
 "net"
 "net/http"
 "sort"
 "strings"
 "time"
)

const remoteAccessPort = "18832"

func remoteLANIPs() []string {
 seen := map[string]bool{}
 interfaces, err := net.Interfaces()
 if err != nil { return nil }
 for _, it := range interfaces {
  if it.Flags&net.FlagUp == 0 || it.Flags&net.FlagLoopback != 0 { continue }
  addrs, err := it.Addrs()
  if err != nil { continue }
  for _, addr := range addrs {
   var ip net.IP
   switch v := addr.(type) {
   case *net.IPNet: ip = v.IP
   case *net.IPAddr: ip = v.IP
   }
   if ip4 := ip.To4(); ip4 != nil && ip4.IsPrivate() { seen[ip4.String()] = true }
  }
 }
 result := make([]string,0,len(seen))
 for ip := range seen {result=append(result,ip)}
 sort.Strings(result)
 return result
}

func remoteLANHost(hostport string) bool {
 host,port,err := net.SplitHostPort(hostport)
 if err != nil || port != remoteAccessPort {return false}
 ip := net.ParseIP(strings.Trim(host,"[]"))
 return ip != nil && (ip.IsPrivate() || ip.IsLoopback())
}

func remoteLANClient(remoteAddr string) bool {
 host,_,err := net.SplitHostPort(remoteAddr)
 if err != nil { return false }
 ip := net.ParseIP(host)
 return ip != nil && (ip.IsPrivate() || ip.IsLoopback())
}

func (a *App) remoteAccessInfo(w http.ResponseWriter,r *http.Request) {
 a.remoteMu.Lock()
 enabled := a.remoteListener != nil
 token := a.remoteToken
 a.remoteMu.Unlock()
 urls := []string{}
 screenURLs := []string{}
 if enabled {
  for _, ip := range remoteLANIPs() {
   urls=append(urls,fmt.Sprintf("http://%s:%s/remote?key=%s",ip,remoteAccessPort,token))
   screenURLs=append(screenURLs,fmt.Sprintf("http://%s:%s/screen?key=%s",ip,remoteAccessPort,token))
  }
 }
 send(w,map[string]any{"enabled":enabled,"urls":urls,"screenUrls":screenURLs,"port":remoteAccessPort,"readOnly":true,"lanOnly":true})
}

func (a *App) stopRemoteAccess() {
 a.remoteMu.Lock()
 srv:=a.remoteServer
 listener:=a.remoteListener
 a.remoteServer=nil
 a.remoteListener=nil
 a.remoteToken=""
 a.remoteFrame=nil
 a.remoteFrameTime=time.Time{}
 a.remoteMu.Unlock()
 if srv!=nil {_=srv.Close()}
 if listener!=nil {_=listener.Close()}
}

func (a *App) remoteAccessManage(w http.ResponseWriter,r *http.Request) {
 if !a.requireLease(w,r) {return}
 var q struct { Action string `json:"action"` }
 if !decode(w,r,&q) {return}
 switch q.Action {
 case "start":
  a.remoteMu.Lock()
  if a.remoteListener==nil {
   listener,err:=net.Listen("tcp4",":"+remoteAccessPort)
   if err!=nil {a.remoteMu.Unlock();fail(w,fmt.Errorf("não foi possível abrir a porta remota %s: %w",remoteAccessPort,err),409);return}
   a.remoteToken=uid()+uid()
   a.remoteListener=listener
   srv:=&http.Server{Handler:a.remoteAccessHandler(),ReadHeaderTimeout:5*time.Second,IdleTimeout:60*time.Second,MaxHeaderBytes:16384}
   a.remoteServer=srv
   go func(){
    if err:=srv.Serve(listener);err!=nil&&!errors.Is(err,http.ErrServerClosed){log.Printf("painel remoto: %v",err)}
   }()
  }
  a.remoteMu.Unlock()
  a.remoteAccessInfo(w,r)
 case "stop":
  a.stopRemoteAccess()
  a.remoteAccessInfo(w,r)
 default:
  fail(w,errors.New("ação remota inválida"),400)
 }
}

func (a *App) remoteAccessHandler() http.Handler {
 sub,_:=fs.Sub(assets,"web")
 static:=http.FileServer(http.FS(sub))
 return http.HandlerFunc(func(w http.ResponseWriter,r *http.Request) {
  w.Header().Set("X-Content-Type-Options","nosniff")
  w.Header().Set("X-Frame-Options","DENY")
  w.Header().Set("Referrer-Policy","no-referrer")
  w.Header().Set("Cache-Control","no-store")
  w.Header().Set("Content-Security-Policy","default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; media-src 'self' blob:; img-src 'self' data: blob:; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'")
  if !remoteLANHost(r.Host)||!remoteLANClient(r.RemoteAddr) {
   fail(w,errors.New("acesso permitido somente na rede local privada"),403);return
  }
  if r.Method!=http.MethodGet && r.Method!=http.MethodHead {
   fail(w,errors.New("acesso remoto em modo de visualização: nenhuma operação será executada"),http.StatusForbidden);return
  }
  if origin:=r.Header.Get("Origin");origin!=""&&origin!="http://"+r.Host {
   fail(w,errors.New("origem remota não autorizada"),403);return
  }
  a.remoteMu.Lock()
  token:=a.remoteToken
  active:=a.remoteListener!=nil
  a.remoteMu.Unlock()
  if !active||token=="" {fail(w,errors.New("acesso remoto desativado"),403);return}
  if (r.URL.Path=="/remote"||r.URL.Path=="/screen")&&r.URL.Query().Has("key") {
   if !equal(r.URL.Query().Get("key"),token) {fail(w,errors.New("chave de acesso inválida"),401);return}
   http.SetCookie(w,&http.Cookie{Name:"catarina_remote_session",Value:token,Path:"/",HttpOnly:true,SameSite:http.SameSiteStrictMode})
   http.Redirect(w,r,r.URL.Path,http.StatusSeeOther)
   return
  }
  cookie,err:=r.Cookie("catarina_remote_session")
  if err!=nil||!equal(cookie.Value,token) {fail(w,errors.New("abra o link de acesso remoto fornecido no estúdio"),401);return}
  switch r.URL.Path {
  case "/remote":
   content,err:=assets.ReadFile("web/index.html")
   if err!=nil {fail(w,err,500);return}
   w.Header().Set("Content-Type","text/html; charset=utf-8")
   _,_=w.Write(content)
  case "/screen":
   content,err:=assets.ReadFile("web/remote-screen-r4p40.html")
   if err!=nil {fail(w,err,500);return}
   w.Header().Set("Content-Type","text/html; charset=utf-8")
   _,_=w.Write(content)
  case "/api/screen-frame": a.remoteFrameGet(w,r)
  case "/api/state":
   s:=a.store
   s.mu.Lock()
   send(w,map[string]any{"state":s.state,"version":version,"platform":"remote","serverTime":time.Now().Format(time.RFC3339)})
   s.mu.Unlock()
  case "/api/plan-window": a.planWindowInfo(w,r)
  case "/api/upcoming": a.upcoming(w,r)
  case "/api/text-plan": a.textPlanInfo(w,r)
  case "/api/map-plan": a.mapPlanInfo(w,r)
  case "/api/plan-folders": a.planFoldersInfo(w,r)
  case "/api/weather": a.weatherInfo(w,r)
  case "/api/history": a.history(w,r)
  case "/api/native-program": a.nativeProgramHandler(w,r)
  case "/api/automation-health": send(w,a.automationHealth(time.Now()))
  case "/api/studio-logo": a.studioLogo(w,r)
  default:
   if strings.HasPrefix(r.URL.Path,"/api/") {
    fail(w,errors.New("endpoint não disponível no painel remoto"),http.StatusForbidden);return
   }
   extension := ""
   if i:=strings.LastIndexByte(r.URL.Path,'.');i>=0 {extension=strings.ToLower(r.URL.Path[i:])}
   switch extension {
   case ".js",".css",".svg",".png",".jpg",".jpeg",".webp",".ico",".woff",".woff2":
    static.ServeHTTP(w,r)
   default: http.NotFound(w,r)
   }
  }
 })
}
