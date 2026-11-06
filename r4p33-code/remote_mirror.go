package main

// R4P40: imagens da janela escolhida explicitamente pelo operador no navegador
// local. O painel remoto só lê quadros JPEG; nenhum segundo motor de áudio.
import (
 "bytes"
 "errors"
 "image/jpeg"
 "io"
 "net/http"
 "strconv"
 "time"
)

const remoteFrameLimit int64 = 2 << 20

func validateRemoteJPEG(data []byte) error {
 if len(data)==0 || int64(len(data))>remoteFrameLimit {return errors.New("quadro JPEG fora do limite")}
 cfg,err:=jpeg.DecodeConfig(bytes.NewReader(data))
 if err!=nil {return errors.New("quadro JPEG inválido")}
 if cfg.Width<80||cfg.Height<60||cfg.Width>1920||cfg.Height>1200 {return errors.New("resolução de quadro não permitida")}
 return nil
}

func (a *App) remoteFrameUpload(w http.ResponseWriter,r *http.Request) {
 if !a.requireLease(w,r) {return}
 if r.Header.Get("Content-Type")!="image/jpeg" {fail(w,errors.New("envie somente JPEG"),415);return}
 a.remoteMu.Lock()
 enabled:=a.remoteListener!=nil
 a.remoteMu.Unlock()
 if !enabled {fail(w,errors.New("ative o acesso remoto no estúdio"),409);return}
 r.Body=http.MaxBytesReader(w,r.Body,remoteFrameLimit)
 payload,err:=io.ReadAll(r.Body)
 if err!=nil {fail(w,errors.New("quadro excede o limite"),413);return}
 if err:=validateRemoteJPEG(payload);err!=nil {fail(w,err,400);return}
 a.remoteMu.Lock()
 if a.remoteListener==nil {a.remoteMu.Unlock();fail(w,errors.New("acesso remoto desativado"),409);return}
 a.remoteFrame=append(a.remoteFrame[:0],payload...)
 a.remoteFrameTime=time.Now()
 a.remoteMu.Unlock()
 w.WriteHeader(http.StatusNoContent)
}

func (a *App) remoteFrameGet(w http.ResponseWriter,r *http.Request) {
 a.remoteMu.Lock()
 age:=time.Since(a.remoteFrameTime)
 data:=a.remoteFrame
 if len(data)>0 {data=append([]byte(nil),data...)}
 a.remoteMu.Unlock()
 if len(data)==0 || age>5*time.Second {
  w.WriteHeader(http.StatusNoContent)
  return
 }
 w.Header().Set("Content-Type","image/jpeg")
 w.Header().Set("Content-Length",strconv.Itoa(len(data)))
 _,_=w.Write(data)
}
