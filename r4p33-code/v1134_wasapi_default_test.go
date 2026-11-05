package main

import "testing"

func TestV1134WASAPIDefaultAndWebFallbackPersist(t *testing.T) {
	s, err := openStore(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	if s.state.Settings.OfficialEngine != "wasapi" {
		t.Fatalf("WASAPI deveria ser o motor padrao: %q", s.state.Settings.OfficialEngine)
	}
	if s.state.Settings.ButtonsEngine != "wasapi" || s.state.Settings.CueEngine != "wasapi" || s.state.Settings.AuxEngine != "wasapi" {
		t.Fatalf("as 4 saidas deveriam iniciar com motor WASAPI: %+v", s.state.Settings)
	}
	if err := s.update(func(st *State) error {
		st.Settings.OfficialEngine = "web"
		st.Settings.WASAPIOfficialDevice = "saida-wasapi-usb"
		st.Settings.WASAPIButtonsDevice = "saida-botoes"
		st.Settings.WASAPICueDevice = "saida-fone"
		st.Settings.WASAPIAuxDevice = "saida-aux"
		st.Settings.CueEngine = "web"
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	reopened, err := openStore(s.dir)
	if err != nil {
		t.Fatal(err)
	}
	if reopened.state.Settings.OfficialEngine != "web" || reopened.state.Settings.WASAPIOfficialDevice != "saida-wasapi-usb" ||
		reopened.state.Settings.WASAPIButtonsDevice != "saida-botoes" || reopened.state.Settings.WASAPICueDevice != "saida-fone" ||
		reopened.state.Settings.WASAPIAuxDevice != "saida-aux" || reopened.state.Settings.CueEngine != "web" {
		t.Fatalf("motor anterior ou saida WASAPI nao foram salvos: %+v", reopened.state.Settings)
	}
	bad := reopened.state.Settings
	bad.OfficialEngine = "desconhecido"
	if validSettings(bad) {
		t.Fatal("motor inexistente foi aceito")
	}
}
