package main

import (
 "net"
 "net/http"
 "net/http/httptest"
 "strings"
 "testing"
)

func TestR4P38RemoteLANRestriction(t *testing.T) {
 cases:=[]struct{host string;ok bool}{
  {"192.168.1.10:18832",true},
  {"10.0.0.8:18832",true},
  {"127.0.0.1:18832",true},
  {"public.example.com:18832",false},
  {"8.8.8.8:18832",false},
  {"192.168.1.10:18831",false},
 }
 for _,c:=range cases {if got:=remoteLANHost(c.host);got!=c.ok {t.Errorf("%s got %t want %t",c.host,got,c.ok)}}
 if remoteLANClient("8.8.8.8:50000") {t.Fatal("remote internet clients may not use LAN observer")}
}

func TestR4P38ObserverNeverGetsControlEndpoints(t *testing.T) {
 listener,err:=net.Listen("tcp4","127.0.0.1:0")
 if err!=nil {t.Fatal(err)}
 defer listener.Close()
 token:=strings.Repeat("a",64)
 a:=&App{store:&Store{state:defaults()},remoteListener:listener,remoteToken:token}
 handler:=a.remoteAccessHandler()
 req:=httptest.NewRequest("GET","http://192.168.1.9:18832/remote?key="+token,nil)
 req.Host="192.168.1.9:18832"
 req.RemoteAddr="192.168.1.12:51234"
 rec:=httptest.NewRecorder();handler.ServeHTTP(rec,req)
 if rec.Code!=http.StatusSeeOther {t.Fatalf("remote login=%d %s",rec.Code,rec.Body.String())}
 cookies:=rec.Result().Cookies()
 if len(cookies)!=1||!cookies[0].HttpOnly {t.Fatal("missing HttpOnly remote session")}
 makeReq:=func(method,path string)*http.Request{
  q:=httptest.NewRequest(method,"http://192.168.1.9:18832"+path,nil)
  q.Host="192.168.1.9:18832"
  q.RemoteAddr="192.168.1.12:51234"
  q.AddCookie(cookies[0]);return q
 }
 rec=httptest.NewRecorder();handler.ServeHTTP(rec,makeReq("GET","/api/state"))
 if rec.Code!=200 {t.Fatalf("observer state=%d %s",rec.Code,rec.Body.String())}
 for _,path:=range []string{"/api/queue","/api/lease","/api/native-program","/api/upload"}{
  rec=httptest.NewRecorder();handler.ServeHTTP(rec,makeReq("POST",path))
  if rec.Code!=403 {t.Errorf("POST %s unexpectedly allowed: %d",path,rec.Code)}
 }
 rec=httptest.NewRecorder();handler.ServeHTTP(rec,makeReq("GET","/api/credentials"))
 if rec.Code!=403 {t.Errorf("credentials exposed via viewer: %d",rec.Code)}
 rec=httptest.NewRecorder();handler.ServeHTTP(rec,makeReq("GET","/"))
 if rec.Code!=404 {t.Errorf("viewer root should be unavailable: %d",rec.Code)}
 rec=httptest.NewRecorder();handler.ServeHTTP(rec,makeReq("GET","/remote"))
 if rec.Code!=200 {t.Errorf("viewer UI unavailable: %d",rec.Code)}
 without:=httptest.NewRequest("GET","http://192.168.1.9:18832/api/state",nil)
 without.RemoteAddr="192.168.1.12:51234"
 rec=httptest.NewRecorder();handler.ServeHTTP(rec,without)
 if rec.Code!=401 {t.Errorf("viewer did not require session: %d",rec.Code)}
}
