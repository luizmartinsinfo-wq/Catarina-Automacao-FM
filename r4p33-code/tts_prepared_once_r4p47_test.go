package main

import (
 "context"
 "testing"
 "time"
)

// A static automatic command generates one audio file for one queue entry.
// Refreshing the grade, advancing time or another preparing worker must
// reuse that exact file rather than contacting the TTS provider again.
func TestR4P47StaticQueuedTTSIsGeneratedOnlyOnce(t *testing.T) {
 a, command, _ := speechFixture(t)
 entry := queueSpeech(t, a, command)
 if err := a.store.update(func(st *State) error {
  idx := speechIndex(st, entry.TrackID)
  if idx < 0 { t.Fatal("comando não encontrado") }
  st.SpeechCommands[idx].Text = "Bom dia! Rádio Catarina FM, a rádio da nossa terra."
  return nil
 }); err != nil {
  t.Fatal(err)
 }
 first, prepared, err := a.prepareSpeechEntry(context.Background(), entry.ID, time.Now())
 if err != nil { t.Fatal(err) }
 if prepared == nil || first.ID == "" || prepared.TrackID != first.ID {
  t.Fatal("primeira locução não permaneceu salva na entrada")
 }
 until, err := time.Parse(time.RFC3339Nano, prepared.ValidUntil)
 if err != nil || until.Before(time.Now().Add(300*24*time.Hour)) {
  t.Fatal("locução estática perderia validade e seria gerada novamente antes da execução")
 }
 a.synthesize = func(context.Context, SpeechRequest, string) error {
  t.Fatal("proibido solicitar ao serviço TTS uma segunda geração do mesmo áudio pronto")
  return nil
 }
 again, cached, err := a.prepareSpeechEntry(context.Background(), entry.ID, time.Now().Add(2*time.Hour))
 if err != nil { t.Fatal(err) }
 if cached == nil || again.ID != first.ID || cached.TrackID != first.ID {
  t.Fatal("segundo preparo não reutilizou a gravação vinculada à entrada")
 }
}
