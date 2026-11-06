package main

import (
 "bytes"
 "image"
 "image/jpeg"
 "net"
 "net/http"
 "net/http/httptest"
 "strings"
 "testing"
 "time"
)

func sampleRemoteFrame(t *testing.T) []byte {
 t.Helper()
 b:=new(bytes.Buffer)
 if err:=jpeg.Encode(b,image.NewRGBA(image.Rect(0,0,100,70)),nil);err!=nil {t.Fatal(err)}
 return b.Bytes()
}

func TestR4P40ValidatesRemoteJPEG(t *testing.T) {
 frame:=sampleRemoteFrame(t)
 if err:=validateRemoteJPEG(frame);err!=nil {t.Fatalf("valid frame refused: %v",err)}
 if validateRemoteJPEG([]byte("not a jpeg"))==nil {t.Fatal("non-JPEG data accepted")}
 if validateRemoteJPEG(bytes.Repeat([]byte{0},int(remoteFrameLimit)+1))==nil {t.Fatal("oversized data accepted")}
}

func TestR4P40ScreenNeedsCookieAndIsReadOnly(t *testing.T) {
 listener,err:=net.Listen("tcp4","127.0.0.1:0")
 if err!=nil {t.Fatal(err)}
 defer listener.Close()
 token:=strings.Repeat("b",64)
 frame:=sampleRemoteFrame(t)
 a:=&App{store:&Store{state:defaults()},remoteListener:listener,remoteToken:token,remoteFrame:frame,remoteFrameTime:time.Now()}
 handler:=a.remoteAccessHandler()
 request:=func(method,path string,cookie bool)*http.Request {
  r:=httptest.NewRequest(method,"http://192.168.3.132:18832"+path,nil)
  r.Host="192.168.3.132:18832"
  r.RemoteAddr="192.168.3.91:54123"
  if cookie {r.AddCookie(&http.Cookie{Name:"catarina_remote_session",Value:token})}
  return r
 }
 rec:=httptest.NewRecorder()
 handler.ServeHTTP(rec,request("GET","/screen?key="+token,false))
 if rec.Code!=303 {t.Fatalf("screen login=%d",rec.Code)}
 rec=httptest.NewRecorder()
 handler.ServeHTTP(rec,request("GET","/screen",true))
 if rec.Code!=200 || !strings.Contains(rec.Body.String(),"Espelhamento real") {t.Fatalf("screen viewer=%d",rec.Code)}
 rec=httptest.NewRecorder()
 handler.ServeHTTP(rec,request("GET","/api/screen-frame",true))
 if rec.Code!=200 || rec.Header().Get("Content-Type")!="image/jpeg" {t.Fatalf("screen frame=%d",rec.Code)}
 rec=httptest.NewRecorder()
 handler.ServeHTTP(rec,request("GET","/api/screen-frame",false))
 if rec.Code!=401 {t.Fatalf("screen unauthenticated=%d",rec.Code)}
 rec=httptest.NewRecorder()
 handler.ServeHTTP(rec,request("POST","/api/screen-frame",true))
 if rec.Code!=403 {t.Fatalf("remote control unexpectedly allowed=%d",rec.Code)}
 a.stopRemoteAccess()
 if len(a.remoteFrame)!=0 {t.Fatal("screen frame retained after access disabled")}
}
